#include "config.hpp"
#include "ws/server.hpp"
#include "components/component.hpp"
#include "binary/binary_writer.hpp"
#include "binary/binary_reader.hpp"
#include "binary/binary_types.hpp"
#include "generated/binary_client_js.hpp"
#include "app/app_loader.hpp"
#include "app/cli.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <functional>
#include <random>
#include <unordered_map>
#include <vector>

using namespace streaming;

// Global loaded app (single instance)
static std::unique_ptr<app::loaded_app> g_app;

// Per-session state: session_id -> app_state_t
static std::unordered_map<std::string, app_state_t> session_states;

// Track if client signaled ready for binary messages (BINARY_MODE_READY received)
static std::unordered_map<std::string, bool> session_binary_ready;

// Random IDs prevent session hijacking and ensure uniqueness across restarts
std::string generate_session_id() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static const char* chars = "abcdefghijklmnopqrstuvwxyz0123456789";
    std::uniform_int_distribution<> dis(0, 35);
    
    std::string id;
    for (int i = 0; i < 8; ++i) {
        id += chars[dis(gen)];
    }
    return id;
}

// Escape special characters for JSON string (needed for LOAD_JS_MODULE message)
std::string escape_json_string(const std::string& input) {
    std::string output;
    output.reserve(input.size() * 1.1);  // Reserve slightly more space
    
    for (char c : input) {
        switch (c) {
            case '"':  output += "\\\""; break;
            case '\\': output += "\\\\"; break;
            case '\b': output += "\\b"; break;
            case '\f': output += "\\f"; break;
            case '\n': output += "\\n"; break;
            case '\r': output += "\\r"; break;
            case '\t': output += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    // Control characters - escape as \uXXXX
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                    output += buf;
                } else {
                    output += c;
                }
        }
    }
    
    return output;
}

// Build HELLO message with supportsBinary flag (JSON format for initial handshake)
std::string build_hello_message(const std::string& session_id) {
    return R"({"type":"HELLO","payload":{"sessionId":")" + session_id + 
           R"(","version":"1.0.0","supportsBinary":true}})";
}

// Build LOAD_JS_MODULE message with embedded JS code (JSON format for initial handshake)
std::string build_load_js_module_message() {
    // Get JS code from generated header (no minification, directly from binary-client.js)
    std::string js_code(reinterpret_cast<const char*>(public_js_binary_client_js),
                        public_js_binary_client_js_len);
    
    // Escape for JSON
    std::string escaped = escape_json_string(js_code);
    
    // Build JSON message
    return R"({"type":"LOAD_JS_MODULE","payload":{"moduleId":"binary-client","version":"1.0.0","code":")" + 
           escaped + R"("}})";
}

// User action data parsed from binary message
struct UserAction {
    std::string component_id;
    std::string action;
    std::string data_value;  // Extracted "value" from data map for input events
};

// Parse binary USER_ACTION message
UserAction parse_binary_user_action(const uint8_t* data, size_t len) {
    UserAction result;
    
    try {
        BinaryReader reader(data, len);
        
        // Skip header (8 bytes)
        reader.read_uint8();  // version
        reader.read_uint8();  // msg_type
        reader.read_uint8();  // flags
        reader.read_uint8();  // reserved
        reader.read_uint32(); // payload_len
        
        // Read payload
        result.component_id = reader.read_string();
        result.action = reader.read_string();
        
        // Read data map and extract "value" key if present
        auto data_map = reader.read_map();
        if (data_map.count("value") > 0) {
            // Get the value - it's stored as a variant in .data field
            const auto& val = data_map["value"];
            if (std::holds_alternative<std::string>(val.data)) {
                result.data_value = std::get<std::string>(val.data);
            } else if (std::holds_alternative<int32_t>(val.data)) {
                result.data_value = std::to_string(std::get<int32_t>(val.data));
            } else if (std::holds_alternative<uint32_t>(val.data)) {
                result.data_value = std::to_string(std::get<uint32_t>(val.data));
            } else if (std::holds_alternative<double>(val.data)) {
                result.data_value = std::to_string(std::get<double>(val.data));
            } else if (std::holds_alternative<bool>(val.data)) {
                result.data_value = std::get<bool>(val.data) ? "true" : "false";
            }
        }
        
        std::cout << "[DEBUG] Parsed USER_ACTION: component='" << result.component_id
                  << "', action='" << result.action
                  << "', data_value='" << result.data_value << "'" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error parsing binary USER_ACTION: " << e.what() << std::endl;
    }
    
    return result;
}

int main(int argc, char* argv[]) {
    // Parse CLI
    cli::options opts;
    if (!cli::parse(argc, argv, opts)) {
        return 1;
    }
    if (opts.show_help) {
        cli::print_usage(argv[0]);
        return 0;
    }
    
    try {
        std::cout << "Starting Streaming WebSocket Server..." << std::endl;
        std::cout << "Port: " << opts.port << std::endl;
        
        // Load single app
        app::app_loader loader;
        g_app = loader.load(opts.app_path);
        if (!g_app) {
            std::cerr << "Failed to load app: " << opts.app_path << std::endl;
            std::cerr << "Error: " << loader.last_error() << std::endl;
            return 1;
        }
        
        std::cout << "App: " << g_app->name << std::endl;
        
        asio::io_context io_context;
        
        // Create WebSocket server - single instance handles all connections
        auto ws_server_ptr = std::make_shared<ws::server>(io_context, opts.port);
        
        // Set WebSocket handlers - lambdas capture session state for per-connection isolation
        ws_server_ptr->set_connect_handler([](std::shared_ptr<ws::connection> conn) {
            // Generate session ID - unique per connection for state isolation
            auto session_id = generate_session_id();
            
            // Create app state via app's create_state()
            app_state_t app_state = g_app->vtable.create_state();
            session_states[session_id] = app_state;
            session_binary_ready[session_id] = false;  // Client not ready for binary yet
            
            // Set binary handler for this connection - ALL messages after handshake are binary
            conn->set_binary_handler([conn, session_id](std::shared_ptr<ws::connection>, const std::vector<uint8_t>& data) {
                auto state_it = session_states.find(session_id);
                if (state_it == session_states.end()) {
                    std::cerr << "Session not found: " << session_id << std::endl;
                    return;
                }
                
                auto app_state = state_it->second;
                
                // Parse binary message
                if (data.size() < 8) {
                    std::cerr << "Binary message too short" << std::endl;
                    return;
                }
                
                uint8_t msg_type = data[1];  // Second byte is message type
                
                // Handle BINARY_MODE_READY - client signals it's ready for binary messages
                if (msg_type == static_cast<uint8_t>(MsgType::BINARY_MODE_READY)) {
                    std::cout << "[BINARY_MODE_READY] Received from session " << session_id << std::endl;
                    
                    // Mark session as ready
                    session_binary_ready[session_id] = true;
                    
                    // Build context for app
                    app_context_t ctx;
                    ctx.connection = static_cast<void*>(const_cast<std::shared_ptr<ws::connection>*>(&conn));
                    ctx.session_id = session_id.c_str();
                    
                    // Call app's init_ui()
                    g_app->vtable.init_ui(&ctx, app_state);
                    std::cout << "[BINARY] Initialized app '" << g_app->name 
                              << "' for session " << session_id << std::endl;
                    return;
                }
                
                // Check if session is in binary mode
                if (!session_binary_ready[session_id]) {
                    std::cerr << "Session " << session_id << " not ready for binary messages" << std::endl;
                    return;
                }
                
                // Handle USER_ACTION
                if (msg_type == static_cast<uint8_t>(MsgType::USER_ACTION)) {
                    auto action = parse_binary_user_action(data.data(), data.size());
                    
                    // Build context for app
                    app_context_t ctx;
                    ctx.connection = static_cast<void*>(const_cast<std::shared_ptr<ws::connection>*>(&conn));
                    ctx.session_id = session_id.c_str();
                    
                    // Call app's handle_action() with extracted data value
                    g_app->vtable.handle_action(&ctx, app_state,
                                                action.component_id.c_str(),
                                                action.action.c_str(),
                                                action.data_value.c_str());
                }
            });
            
            // Set close handler to clean up session state and prevent memory leaks
            conn->set_close_handler([session_id](std::shared_ptr<ws::connection>) {
                auto it = session_states.find(session_id);
                if (it != session_states.end()) {
                    // Destroy app state via app's destroy_state()
                    g_app->vtable.destroy_state(it->second);
                    session_states.erase(it);
                    std::cout << "Session " << session_id << " closed" << std::endl;
                }
                session_binary_ready.erase(session_id);
            });
            
            // Send HELLO with supportsBinary flag (JSON mode - initial handshake only)
            conn->send(build_hello_message(session_id));
            std::cout << "Sent HELLO with supportsBinary=true for session " << session_id << std::endl;
            
            // Send LOAD_JS_MODULE with binary client code (JSON mode - initial handshake only)
            std::string js_module = build_load_js_module_message();
            conn->send(js_module);
            std::cout << "Sent LOAD_JS_MODULE (" << public_js_binary_client_js_len << " bytes) for session " << session_id << std::endl;
            
            // DO NOT initialize app yet - wait for BINARY_MODE_READY from client
            // The client will send BINARY_MODE_READY after:
            // 1. eval(LOAD_JS_MODULE.code)
            // 2. ws.binaryType = 'arraybuffer'
            // Then server can send binary LOAD_COMPONENT messages
            std::cout << "Waiting for BINARY_MODE_READY from session " << session_id << std::endl;
        });
        
        std::cout << "Server ready at ws://localhost:" << opts.port << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;
        
        // Begin accepting connections - non-blocking, integrates with ASIO event loop
        ws_server_ptr->start();
        
        // Blocking call - ASIO processes all I/O events here
        io_context.run();
        
    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}