#include "config.hpp"
#include "ws/server.hpp"
#include "components/component.hpp"
#include "demo/demo.hpp"
#include "demo/counter_demo.hpp"
#include "demo/echo_demo.hpp"
#include "binary/binary_writer.hpp"
#include "binary/binary_reader.hpp"
#include "binary/binary_types.hpp"
#include "generated/binary_client_js.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <functional>
#include <random>
#include <unordered_map>
#include <vector>

using namespace streaming;

// Server-driven architecture requires per-session state to maintain UI consistency
static std::unordered_map<std::string, std::shared_ptr<demo::demo_state>> session_states;

// Track binary mode per session
static std::unordered_map<std::string, bool> session_binary_mode;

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

// Escape special characters for JSON string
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

// Build HELLO message with supportsBinary flag
std::string build_hello_message(const std::string& session_id) {
    return R"({"type":"HELLO","payload":{"sessionId":")" + session_id + 
           R"(","version":"1.0.0","supportsBinary":true}})";
}

// Build LOAD_JS_MODULE message with embedded JS code
std::string build_load_js_module_message() {
    // Get JS code from generated header
    std::string js_code(reinterpret_cast<const char*>(public_js_binary_client_min_js), 
                        public_js_binary_client_min_js_len);
    
    // Escape for JSON
    std::string escaped = escape_json_string(js_code);
    
    // Build JSON message
    return R"({"type":"LOAD_JS_MODULE","payload":{"moduleId":"binary-client","version":"1.0.0","code":")" + 
           escaped + R"("}})";
}

// Build binary LOAD_COMPONENT message
std::vector<uint8_t> build_load_component_binary(const components::component& comp) {
    BinaryWriter payload;
    
    // Write component fields
    payload.write_string(comp.id);
    payload.write_string(comp.tag);
    payload.write_string(comp.parent_id);
    payload.write_string_array(comp.classes);
    payload.write_string(comp.text_content);
    payload.write_string(comp.inner_html);
    payload.write_string(comp.style);
    
    // Write attributes as map
    payload.write_uint16(static_cast<uint16_t>(comp.attributes.size()));
    for (const auto& [key, value] : comp.attributes) {
        payload.write_string(key);
        payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));  // STRING type
        payload.write_string(value);
    }
    
    // Write events
    payload.write_string_array(comp.events);
    
    // Build complete message with header
    BinaryWriter message;
    
    // Header (8 bytes)
    message.write_uint8(BINARY_PROTOCOL_VERSION);                        // version
    message.write_uint8(static_cast<uint8_t>(MsgType::LOAD_COMPONENT));  // msg_type
    message.write_uint8(static_cast<uint8_t>(Flags::NONE));              // flags
    message.write_uint8(0x00);                                            // reserved
    message.write_uint32(static_cast<uint32_t>(payload.size()));
    
    // Append payload
    const auto& payload_data = payload.get_buffer();
    for (uint8_t byte : payload_data) {
        message.write_uint8(byte);
    }
    
    return message.get_buffer();
}

// Build binary UPDATE_COMPONENT message for text content
std::vector<uint8_t> build_update_component_text(const std::string& id, const std::string& text_content) {
    BinaryWriter payload;
    
    // Component ID
    payload.write_string(id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::TEXT_CONTENT));  // TEXT_CONTENT field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));          // STRING type
    payload.write_string(text_content);
    
    // Build complete message
    BinaryWriter message;
    message.write_uint8(BINARY_PROTOCOL_VERSION);                            // version
    message.write_uint8(static_cast<uint8_t>(MsgType::UPDATE_COMPONENT));    // msg_type
    message.write_uint8(static_cast<uint8_t>(Flags::NONE));                  // flags
    message.write_uint8(0x00);                                                // reserved
    message.write_uint32(static_cast<uint32_t>(payload.size()));
    
    const auto& payload_data = payload.get_buffer();
    for (uint8_t byte : payload_data) {
        message.write_uint8(byte);
    }
    
    return message.get_buffer();
}

// Simple string parsing avoids cJSON dependency in main event loop
struct UserAction {
    std::string type;
    std::string action;
    std::string component_id;
    std::string data;
};

// Helper function to handle USER_ACTION - eliminates duplication between text and binary handlers
void handle_user_action(std::shared_ptr<ws::connection> conn,
                        std::shared_ptr<demo::demo_state> state,
                        const UserAction& action) {
    auto& registry = demo::demo_registry::instance();
    auto demo = registry.get(state->demo_type);
    if (demo) {
        demo->handle_action(conn, *state, action.component_id, action.action, action.data);
    }
}

UserAction parse_user_action(const std::string& json_str) {
    UserAction result;
    
    // Manual string search is faster than full JSON parse for simple message types
    size_t pos = json_str.find("\"type\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 6) + 1;
        size_t end = json_str.find("\"", start);
        result.type = json_str.substr(start, end - start);
    }
    
    // Find componentId - used to route actions to correct handler
    pos = json_str.find("\"componentId\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 14) + 1;
        size_t end = json_str.find("\"", start);
        result.component_id = json_str.substr(start, end - start);
    }
    
    // Find action - determines the type of user interaction (click, input, etc.)
    pos = json_str.find("\"action\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 9) + 1;
        size_t end = json_str.find("\"", start);
        result.action = json_str.substr(start, end - start);
    }
    
    // Find data object - contains additional payload like input values
    pos = json_str.find("\"data\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("{", pos);
        size_t end = json_str.rfind("}") + 1;
        if (start != std::string::npos && end != std::string::npos) {
            result.data = json_str.substr(start, end - start);
        }
    }
    
    return result;
}

// Parse binary USER_ACTION message
UserAction parse_binary_user_action(const uint8_t* data, size_t len) {
    UserAction result;
    result.type = "USER_ACTION";
    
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
        // Skip data map for now
        // result.data = ... (would need to read map)
    } catch (const std::exception& e) {
        std::cerr << "Error parsing binary USER_ACTION: " << e.what() << std::endl;
    }
    
    return result;
}

// Parse SELECT_DEMO message to allow runtime demo switching
std::string parse_demo_selection(const std::string& json_str) {
    size_t pos = json_str.find("\"demoType\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 11) + 1;
        size_t end = json_str.find("\"", start);
        return json_str.substr(start, end - start);
    }
    return "counter";  // default
}

// Register demos - plugin architecture allows adding new demos without modifying core logic
void register_demos() {
    auto& registry = demo::demo_registry::instance();
    registry.register_demo(std::make_unique<demo::counter_demo>());
    registry.register_demo(std::make_unique<demo::echo_demo>());
    
    std::cout << "Registered demos:" << std::endl;
    for (const auto& name : registry.list()) {
        std::cout << "  - " << name << std::endl;
    }
}

int main() {
    try {
        std::cout << "Starting Streaming WebSocket Server (Binary Protocol)..." << std::endl;
        std::cout << "WebSocket Port: " << WS_PORT << std::endl;
        
        // Register demos
        register_demos();
        
        asio::io_context io_context;
        
        // Create WebSocket server - single instance handles all connections
        auto ws_server_ptr = std::make_shared<ws::server>(io_context, WS_PORT);
        
        // Set WebSocket handlers - lambdas capture session state for per-connection isolation
        ws_server_ptr->set_connect_handler([](std::shared_ptr<ws::connection> conn) {
            // Generate session ID - unique per connection for state isolation
            auto session_id = generate_session_id();
            
            // Create state for this session - server-driven architecture requires server-side state
            auto state = std::make_shared<demo::demo_state>();
            state->demo_type = "counter";  // Default demo - can be changed by SELECT_DEMO message
            session_states[session_id] = state;
            session_binary_mode[session_id] = false;  // Start in JSON mode
            session_binary_ready[session_id] = false;  // Client not ready for binary yet
            
            // Set message handler for this connection - each connection has its own handler
            conn->set_message_handler([conn, session_id](std::shared_ptr<ws::connection>, const std::string& data) {
                auto& states = session_states;
                auto it = states.find(session_id);
                if (it == states.end()) {
                    std::cerr << "Session not found: " << session_id << std::endl;
                    return;
                }
                
                auto& state = it->second;
                bool binary_mode = session_binary_mode[session_id];
                
                if (!binary_mode) {
                    // JSON mode - parse as JSON
                    std::cout << "[DEBUG] JSON message: " << data.substr(0, 100) << "..." << std::endl;
                    auto action = parse_user_action(data);
                    
                    if (action.type == "SELECT_DEMO") {
                        std::string demo_type = parse_demo_selection(data);
                        state->demo_type = demo_type;
                        std::cout << "Session " << session_id << " selected demo: " << demo_type << std::endl;
                        
                        auto& registry = demo::demo_registry::instance();
                        auto demo = registry.get(demo_type);
                        if (demo) {
                            demo->init_ui(conn, *state);
                        }
                    } else if (action.type == "USER_ACTION") {
                        handle_user_action(conn, state, action);
                    }
                } else {
                    // Binary mode - data contains raw bytes
                    std::cout << "[DEBUG] Binary message, size: " << data.size() << std::endl;
                    
                    // Parse binary message
                    const uint8_t* binary_data = reinterpret_cast<const uint8_t*>(data.data());
                    uint8_t msg_type = binary_data[1];  // Second byte is message type
                    
                    if (msg_type == static_cast<uint8_t>(MsgType::USER_ACTION)) {  // USER_ACTION
                        auto action = parse_binary_user_action(binary_data, data.size());
                        std::cout << "[DEBUG] Binary USER_ACTION: component='" << action.component_id
                                  << "', action='" << action.action << "'" << std::endl;
                        
                        handle_user_action(conn, state, action);
                    }
                }
            });
            
            // Set binary handler for this connection
            conn->set_binary_handler([conn, session_id](std::shared_ptr<ws::connection>, const std::vector<uint8_t>& data) {
                auto& states = session_states;
                auto it = states.find(session_id);
                if (it == states.end()) {
                    std::cerr << "Session not found: " << session_id << std::endl;
                    return;
                }
                
                auto& state = it->second;
                std::cout << "[DEBUG] Binary handler called, size: " << data.size() << std::endl;
                
                // Parse binary message
                if (data.size() < 8) {
                    std::cerr << "Binary message too short" << std::endl;
                    return;
                }
                
                uint8_t msg_type = data[1];  // Second byte is message type
                
                // Handle BINARY_MODE_READY - client signals it's ready for binary messages
                if (msg_type == static_cast<uint8_t>(MsgType::BINARY_MODE_READY)) {
                    std::cout << "[BINARY_MODE_READY] Received from session " << session_id << std::endl;
                    
                    // Mark session as binary mode and ready
                    session_binary_mode[session_id] = true;
                    session_binary_ready[session_id] = true;
                    
                    // NOW initialize the demo - client is ready for binary LOAD_COMPONENT messages
                    auto& registry = demo::demo_registry::instance();
                    auto demo = registry.get(state->demo_type);
                    if (demo) {
                        demo->init_ui(conn, *state);
                        std::cout << "[BINARY] Initialized demo '" << state->demo_type 
                                  << "' for session " << session_id << std::endl;
                    }
                    return;
                }
                
                // Check if session is in binary mode
                if (!session_binary_ready[session_id]) {
                    std::cerr << "Session " << session_id << " not ready for binary messages" << std::endl;
                    return;
                }
                
                if (msg_type == static_cast<uint8_t>(MsgType::USER_ACTION)) {  // USER_ACTION
                    auto action = parse_binary_user_action(data.data(), data.size());
                    std::cout << "[DEBUG] Binary USER_ACTION: component='" << action.component_id
                              << "', action='" << action.action << "'" << std::endl;
                    
                    handle_user_action(conn, state, action);
                }
            });
            
            // Set close handler to clean up session state and prevent memory leaks
            conn->set_close_handler([session_id](std::shared_ptr<ws::connection>) {
                size_t erased = session_states.erase(session_id);
                session_binary_mode.erase(session_id);
                session_binary_ready.erase(session_id);
                if (erased > 0) {
                    std::cout << "Cleaned up session " << session_id << " on disconnect" << std::endl;
                }
            });
            
            // Send HELLO with supportsBinary flag (JSON mode)
            conn->send(build_hello_message(session_id));
            std::cout << "Sent HELLO with supportsBinary=true for session " << session_id << std::endl;
            
            // Send LOAD_JS_MODULE with binary client code (JSON mode)
            std::string js_module = build_load_js_module_message();
            conn->send(js_module);
            std::cout << "Sent LOAD_JS_MODULE (" << public_js_binary_client_min_js_len << " bytes) for session " << session_id << std::endl;
            
            // DO NOT initialize demo yet - wait for BINARY_MODE_READY from client
            // The client will send BINARY_MODE_READY after:
            // 1. eval(LOAD_JS_MODULE.code)
            // 2. ws.binaryType = 'arraybuffer'
            // Then server can send binary LOAD_COMPONENT messages
            std::cout << "Waiting for BINARY_MODE_READY from session " << session_id << std::endl;
        });
        
        std::cout << "WebSocket server ready at ws://localhost:" << WS_PORT << std::endl;
        std::cout << "Binary protocol enabled" << std::endl;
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