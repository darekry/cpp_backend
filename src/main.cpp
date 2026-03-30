#include "config.hpp"
#include "ws/server.hpp"
#include "components/component.hpp"
#include "binary/binary_writer.hpp"
#include "binary/binary_reader.hpp"
#include "binary/binary_types.hpp"
#include "binary/user_action.hpp"
#include "generated/binary_client_js.hpp"
#include "app/app_loader.hpp"
#include "app/cli.hpp"
#include "ws/connection.hpp"
#include <iostream>
#include <memory>
#include <string>
#include <functional>
#include <random>
#include <unordered_map>
#include <vector>
#include <shared_mutex>
#include <thread>

using namespace streaming;

// Global loaded app (single instance)
static std::unique_ptr<app::loaded_app> g_app;

// Thread-safe per-session state: session_id -> app_state_t
static std::unordered_map<std::string, app_state_t> session_states;
static std::shared_mutex session_states_mutex;

// Thread-safe track if client signaled ready for binary messages
static std::unordered_map<std::string, bool> session_binary_ready;
static std::shared_mutex session_binary_ready_mutex;

// Thread-safe session state helpers
app_state_t get_session_state(const std::string& session_id) {
    std::shared_lock lock(session_states_mutex);
    auto it = session_states.find(session_id);
    return it != session_states.end() ? it->second : nullptr;
}

void set_session_state(const std::string& session_id, app_state_t state) {
    std::unique_lock lock(session_states_mutex);
    session_states[session_id] = state;
}

void erase_session_state(const std::string& session_id) {
    std::unique_lock lock(session_states_mutex);
    session_states.erase(session_id);
}

// Thread-safe binary ready helpers
bool is_binary_ready(const std::string& session_id) {
    std::shared_lock lock(session_binary_ready_mutex);
    auto it = session_binary_ready.find(session_id);
    return it != session_binary_ready.end() ? it->second : false;
}

void set_binary_ready(const std::string& session_id, bool ready) {
    std::unique_lock lock(session_binary_ready_mutex);
    session_binary_ready[session_id] = ready;
}

void erase_binary_ready(const std::string& session_id) {
    std::unique_lock lock(session_binary_ready_mutex);
    session_binary_ready.erase(session_id);
}

// Random IDs prevent session hijacking and ensure uniqueness across restarts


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

// Cached LOAD_JS_MODULE message - built once on startup
static std::string g_cached_js_module;

// Build LOAD_JS_MODULE message with embedded JS code (JSON format for initial handshake)
// CACHED - builds once, reuses for all connections
const std::string& get_load_js_module_message() {
    if (g_cached_js_module.empty()) {
        // Get JS code from generated header (no minification, directly from binary-client.js)
        std::string js_code(reinterpret_cast<const char*>(public_js_binary_client_js),
                            public_js_binary_client_js_len);
        
        // Escape for JSON
        std::string escaped = escape_json_string(js_code);
        
        // Build JSON message
        g_cached_js_module = R"({"type":"LOAD_JS_MODULE","payload":{"moduleId":"binary-client","version":"1.0.0","code":")" +
                             escaped + R"("}})";
    }
    return g_cached_js_module;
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
        
        // Determine thread count
        int thread_count = opts.threads > 0 ? opts.threads : std::thread::hardware_concurrency();
        if (thread_count == 0) thread_count = 1;  // Fallback if hardware_concurrency() fails
        std::cout << "IO Threads: " << thread_count << std::endl;
        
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
            set_session_state(session_id, app_state);
            set_binary_ready(session_id, false);  // Client not ready for binary yet
            
            // Set binary handler for this connection - ALL messages after handshake are binary
            conn->set_binary_handler([conn, session_id](std::shared_ptr<ws::connection>, const std::vector<uint8_t>& data) {
                auto app_state = get_session_state(session_id);
                if (!app_state) {
                    std::cerr << "Session not found: " << session_id << std::endl;
                    return;
                }
                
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
                    set_binary_ready(session_id, true);
                    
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
                if (!is_binary_ready(session_id)) {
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
                    
                    // Call app's handle_action() with ActionCode (uint8_t)
                    g_app->vtable.handle_action(&ctx, app_state,
                                                action.component_id.c_str(),
                                                static_cast<uint8_t>(action.action),  // ActionCode jako uint8_t
                                                action.data_value.c_str());
                }
            });
            
            // Set close handler to clean up session state and prevent memory leaks
            conn->set_close_handler([session_id](std::shared_ptr<ws::connection>) {
                auto app_state = get_session_state(session_id);
                if (app_state) {
                    // Destroy app state via app's destroy_state()
                    g_app->vtable.destroy_state(app_state);
                    erase_session_state(session_id);
                    std::cout << "Session " << session_id << " closed" << std::endl;
                }
                erase_binary_ready(session_id);
            });
            
            // Send HELLO with supportsBinary flag (JSON mode - initial handshake only)
            conn->send(build_hello_message(session_id));
            std::cout << "Sent HELLO with supportsBinary=true for session " << session_id << std::endl;
            
            // Send LOAD_JS_MODULE with binary client code (JSON mode - initial handshake only)
            // Uses cached message - built once, reused for all connections
            conn->send(get_load_js_module_message());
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
        
        // IO Thread Pool - run io_context on multiple threads
        std::vector<std::thread> threads;
        threads.reserve(thread_count);
        
        for (int i = 0; i < thread_count; ++i) {
            threads.emplace_back([&io_context]() {
                io_context.run();
            });
        }
        
        // Wait for all threads to complete
        for (auto& t : threads) {
            t.join();
        }
        
    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}