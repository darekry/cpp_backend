#include "config.hpp"
#include "ws/server.hpp"
#include "components/component.hpp"
#include "demo/demo.hpp"
#include "demo/counter_demo.hpp"
#include "demo/echo_demo.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <functional>
#include <random>
#include <unordered_map>

using namespace streaming;

// Per-connection state storage
static std::unordered_map<std::string, std::shared_ptr<demo::demo_state>> session_states;

// Generate random session ID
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

// Parse user action from JSON string (simplified)
struct UserAction {
    std::string type;
    std::string action;
    std::string component_id;
    std::string data;
};

UserAction parse_user_action(const std::string& json_str) {
    UserAction result;
    
    // Find type
    size_t pos = json_str.find("\"type\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 6) + 1;
        size_t end = json_str.find("\"", start);
        result.type = json_str.substr(start, end - start);
    }
    
    // Find componentId
    pos = json_str.find("\"componentId\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 14) + 1;
        size_t end = json_str.find("\"", start);
        result.component_id = json_str.substr(start, end - start);
    }
    
    // Find action
    pos = json_str.find("\"action\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 9) + 1;
        size_t end = json_str.find("\"", start);
        result.action = json_str.substr(start, end - start);
    }
    
    // Find data object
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

// Parse SELECT_DEMO message
std::string parse_demo_selection(const std::string& json_str) {
    size_t pos = json_str.find("\"demoType\"");
    if (pos != std::string::npos) {
        size_t start = json_str.find("\"", pos + 11) + 1;
        size_t end = json_str.find("\"", start);
        return json_str.substr(start, end - start);
    }
    return "counter";  // default
}

// Register demos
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
        std::cout << "Starting Streaming WebSocket Server..." << std::endl;
        std::cout << "WebSocket Port: " << WS_PORT << std::endl;
        
        // Register demos
        register_demos();
        
        asio::io_context io_context;
        
        // Create WebSocket server
        auto ws_server_ptr = std::make_shared<ws::server>(io_context, WS_PORT);
        
        // Set WebSocket handlers
        ws_server_ptr->set_connect_handler([](std::shared_ptr<ws::connection> conn) {
            // Generate session ID
            auto session_id = generate_session_id();
            
            // Create state for this session with default demo
            auto state = std::make_shared<demo::demo_state>();
            state->demo_type = "counter";  // Default demo
            session_states[session_id] = state;
            
            // Set message handler for this connection
            conn->set_message_handler([conn, session_id](std::shared_ptr<ws::connection>, const std::string& data) {
                auto& states = session_states;
                auto it = states.find(session_id);
                if (it == states.end()) {
                    std::cerr << "Session not found: " << session_id << std::endl;
                    return;
                }
                
                auto& state = it->second;
                std::cout << "[DEBUG] Received message: " << data << std::endl;
                auto action = parse_user_action(data);
                std::cout << "[DEBUG] Parsed action: type='" << action.type
                          << "', componentId='" << action.component_id
                          << "', action='" << action.action << "'" << std::endl;
                
                if (action.type == "SELECT_DEMO") {
                    // Parse demo selection
                    std::string demo_type = parse_demo_selection(data);
                    state->demo_type = demo_type;
                    
                    std::cout << "Session " << session_id << " selected demo: " << demo_type << std::endl;
                    
                    // Get demo and initialize UI
                    auto& registry = demo::demo_registry::instance();
                    auto demo = registry.get(demo_type);
                    if (demo) {
                        demo->init_ui(conn, *state);
                    } else {
                        std::cerr << "Demo not found: " << demo_type << std::endl;
                    }
                } else if (action.type == "USER_ACTION") {
                    // Get current demo
                    auto& registry = demo::demo_registry::instance();
                    auto demo = registry.get(state->demo_type);
                    if (demo) {
                        demo->handle_action(conn, *state, action.component_id, action.action, action.data);
                    }
                }
            });
            
            // Send HELLO
            conn->send(components::message_builder::hello(session_id));
            
            std::cout << "New session: " << session_id << std::endl;
            
            // Immediately initialize default demo UI (server-driven architecture)
            auto& registry = demo::demo_registry::instance();
            auto demo = registry.get("counter");
            if (demo) {
                demo->init_ui(conn, *state);
                std::cout << "Initialized default demo (counter) for session " << session_id << std::endl;
            }
        });
        
        std::cout << "WebSocket server ready at ws://localhost:" << WS_PORT << std::endl;
        std::cout << "Use Bun (dev) or Caddy (prod) to serve static files" << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;
        
        // Start WS server accepting
        ws_server_ptr->start();
        
        // Run event loop
        io_context.run();
        
    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}