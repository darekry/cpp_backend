#include "config.hpp"
#include "ws/server.hpp"
#include "ws/ssl_server.hpp"
#include "ws/ssl_connection.hpp"
#include "components/component.hpp"
#include "binary/binary_writer.hpp"
#include "binary/binary_reader.hpp"
#include "binary/binary_types.hpp"
#include "binary/user_action.hpp"
#include "generated/binary_client_js.hpp"
#include "app/app_loader.hpp"
#include "app/cli.hpp"
#include "ws/connection.hpp"
#include <asio/ssl.hpp>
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

// Combined session data - reduces mutex contention from 2 locks to 1 per operation
struct session_data {
    app_state_t state = nullptr;
    bool binary_ready = false;
};

// Thread-safe per-session state: session_id -> session_data
static std::unordered_map<std::string, session_data> sessions;
static std::shared_mutex sessions_mutex;

// Thread-safe session helpers - SINGLE mutex for all operations
app_state_t get_session_state(const std::string& session_id) {
    std::shared_lock lock(sessions_mutex);
    auto it = sessions.find(session_id);
    return it != sessions.end() ? it->second.state : nullptr;
}

void set_session_state(const std::string& session_id, app_state_t state) {
    std::unique_lock lock(sessions_mutex);
    sessions[session_id].state = state;
}

void erase_session_state(const std::string& session_id) {
    std::unique_lock lock(sessions_mutex);
    sessions.erase(session_id);
}

// Thread-safe binary ready helpers - SAME mutex, no double-locking
bool is_binary_ready(const std::string& session_id) {
    std::shared_lock lock(sessions_mutex);
    auto it = sessions.find(session_id);
    return it != sessions.end() ? it->second.binary_ready : false;
}

void set_binary_ready(const std::string& session_id, bool ready) {
    std::unique_lock lock(sessions_mutex);
    sessions[session_id].binary_ready = ready;
}

void erase_binary_ready(const std::string& session_id) {
    // No-op - session_data is erased together with erase_session_state
}

// Combined operation - get both state and binary_ready in ONE lock
std::pair<app_state_t, bool> get_session_data(const std::string& session_id) {
    std::shared_lock lock(sessions_mutex);
    auto it = sessions.find(session_id);
    if (it == sessions.end()) {
        return {nullptr, false};
    }
    return {it->second.state, it->second.binary_ready};
}

// Session ID generator is defined in connection.cpp
extern std::string generate_session_id();


// ==================== TLS Support ====================

// Create SSL context for TLS/WSS
std::unique_ptr<asio::ssl::context> create_ssl_context(
    const std::string& cert_path,
    const std::string& key_path)
{
    auto ctx = std::make_unique<asio::ssl::context>(asio::ssl::context::tlsv12);
    
    try {
        ctx->use_certificate_chain_file(cert_path);
        ctx->use_private_key_file(key_path, asio::ssl::context::pem);
        ctx->set_options(
            asio::ssl::context::default_workarounds |
            asio::ssl::context::no_sslv2 |
            asio::ssl::context::no_sslv3 |
            asio::ssl::context::single_dh_use
        );
        
        // Configure secure cipher suites (TLS 1.2+)
        // Only allow AEAD ciphers with forward secrecy
        const char* cipher_list =
            "ECDHE-ECDSA-AES128-GCM-SHA256:"
            "ECDHE-RSA-AES128-GCM-SHA256:"
            "ECDHE-ECDSA-AES256-GCM-SHA384:"
            "ECDHE-RSA-AES256-GCM-SHA384:"
            "ECDHE-ECDSA-CHACHA20-POLY1305:"
            "ECDHE-RSA-CHACHA20-POLY1305";
        
        if (SSL_CTX_set_cipher_list(ctx->native_handle(), cipher_list) != 1) {
            std::cerr << "[TLS WARNING] Failed to set cipher list, using defaults" << std::endl;
        } else {
            std::cout << "[TLS] Cipher suites configured (AEAD + forward secrecy)" << std::endl;
        }
        
        std::cout << "[TLS] SSL context created successfully" << std::endl;
        std::cout << "[TLS] Certificate: " << cert_path << std::endl;
        std::cout << "[TLS] Private key: " << key_path << std::endl;
        
    } catch (std::exception& e) {
        std::cerr << "[TLS ERROR] Failed to create SSL context: " << e.what() << std::endl;
        return nullptr;
    }
    
    return ctx;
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

// ==================== Non-TLS Server Setup ====================

void setup_non_tls_server(std::shared_ptr<ws::server> ws_server_ptr) {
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
            // OPTIMIZATION: Get both state and binary_ready in ONE lock
            auto [app_state, binary_ready] = get_session_data(session_id);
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
                // Mark session as ready
                set_binary_ready(session_id, true);
                
                // Build context for app
                app_context_t ctx;
                ctx.connection = static_cast<void*>(const_cast<std::shared_ptr<ws::connection>*>(&conn));
                ctx.session_id = session_id.c_str();
                ctx.is_tls_connection = false;  // Non-TLS connection
                
                // Call app's init_ui()
                g_app->vtable.init_ui(&ctx, app_state);
                return;
            }
            
            // Check if session is in binary mode (already have this from get_session_data)
            if (!binary_ready) {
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
                ctx.is_tls_connection = false;  // Non-TLS connection
                
                // Call app's handle_action() with ActionCode (uint8_t)
                // Pass binary-serialized data map instead of just "value" string
                const char* data_ptr = action.data_binary.empty()
                    ? action.data_value.c_str()
                    : reinterpret_cast<const char*>(action.data_binary.data());
                g_app->vtable.handle_action(&ctx, app_state,
                                            action.component_id.c_str(),
                                            action.numeric_id,  // v1.4: numeric_id for fast routing
                                            static_cast<uint8_t>(action.action),  // ActionCode jako uint8_t
                                            data_ptr);
            }
        });
        
        // Set close handler to clean up session state and prevent memory leaks
        conn->set_close_handler([session_id](std::shared_ptr<ws::connection>) {
            auto app_state = get_session_state(session_id);
            if (app_state) {
                // Destroy app state via app's destroy_state()
                g_app->vtable.destroy_state(app_state);
                erase_session_state(session_id);
            }
            erase_binary_ready(session_id);
        });
        
        // Send HELLO with supportsBinary flag (JSON mode - initial handshake only)
        conn->send(build_hello_message(session_id));
        
        // Send LOAD_JS_MODULE with binary client code (JSON mode - initial handshake only)
        // Uses cached message - built once, reused for all connections
        conn->send(get_load_js_module_message());
        
        // DO NOT initialize app yet - wait for BINARY_MODE_READY from client
        // The client will send BINARY_MODE_READY after:
        // 1. eval(LOAD_JS_MODULE.code)
        // 2. ws.binaryType = 'arraybuffer'
        // Then server can send binary LOAD_COMPONENT messages
    });
}

// ==================== TLS Server Setup ====================

void setup_tls_server(std::shared_ptr<ws::ssl_server> ws_server_ptr) {
    // Set WebSocket handlers for SSL connections
    ws_server_ptr->set_connect_handler([](std::shared_ptr<ws::ssl_connection> conn) {
        // Generate session ID - unique per connection for state isolation
        auto session_id = generate_session_id();
        
        // Create app state via app's create_state()
        app_state_t app_state = g_app->vtable.create_state();
        set_session_state(session_id, app_state);
        set_binary_ready(session_id, false);  // Client not ready for binary yet
        
        // Set binary handler for this connection - ALL messages after handshake are binary
        conn->set_binary_handler([conn, session_id](std::shared_ptr<ws::ssl_connection>, const std::vector<uint8_t>& data) {
            // OPTIMIZATION: Get both state and binary_ready in ONE lock
            auto [app_state, binary_ready] = get_session_data(session_id);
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
                // Mark session as ready
                set_binary_ready(session_id, true);
                
                // Build context for app
                app_context_t ctx;
                ctx.connection = static_cast<void*>(const_cast<std::shared_ptr<ws::ssl_connection>*>(&conn));
                ctx.session_id = session_id.c_str();
                ctx.is_tls_connection = true;  // TLS connection
                
                // Call app's init_ui()
                g_app->vtable.init_ui(&ctx, app_state);
                return;
            }
            
            // Check if session is in binary mode (already have this from get_session_data)
            if (!binary_ready) {
                std::cerr << "Session " << session_id << " not ready for binary messages" << std::endl;
                return;
            }
            
            // Handle USER_ACTION
            if (msg_type == static_cast<uint8_t>(MsgType::USER_ACTION)) {
                auto action = parse_binary_user_action(data.data(), data.size());
                
                // Build context for app
                app_context_t ctx;
                ctx.connection = static_cast<void*>(const_cast<std::shared_ptr<ws::ssl_connection>*>(&conn));
                ctx.session_id = session_id.c_str();
                ctx.is_tls_connection = true;  // TLS connection
                
                // Call app's handle_action() with ActionCode (uint8_t)
                // Pass binary-serialized data map instead of just "value" string
                const char* data_ptr = action.data_binary.empty()
                    ? action.data_value.c_str()
                    : reinterpret_cast<const char*>(action.data_binary.data());
                g_app->vtable.handle_action(&ctx, app_state,
                                            action.component_id.c_str(),
                                            action.numeric_id,  // v1.4: numeric_id for fast routing
                                            static_cast<uint8_t>(action.action),  // ActionCode jako uint8_t
                                            data_ptr);
            }
        });
        
        // Set close handler to clean up session state and prevent memory leaks
        conn->set_close_handler([session_id](std::shared_ptr<ws::ssl_connection>) {
            auto app_state = get_session_state(session_id);
            if (app_state) {
                // Destroy app state via app's destroy_state()
                g_app->vtable.destroy_state(app_state);
                erase_session_state(session_id);
            }
            erase_binary_ready(session_id);
        });
        
        // Send HELLO with supportsBinary flag (JSON mode - initial handshake only)
        conn->send(build_hello_message(session_id));
        
        // Send LOAD_JS_MODULE with binary client code (JSON mode - initial handshake only)
        // Uses cached message - built once, reused for all connections
        conn->send(get_load_js_module_message());
        
        // DO NOT initialize app yet - wait for BINARY_MODE_READY from client
        // The client will send BINARY_MODE_READY after:
        // 1. eval(LOAD_JS_MODULE.code)
        // 2. ws.binaryType = 'arraybuffer'
        // Then server can send binary LOAD_COMPONENT messages
    });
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
        
        // ==================== Conditional TLS/non-TLS startup ====================
        
        if (opts.tls_enabled) {
            // TLS/WSS mode
            std::cout << "Mode: TLS/WSS (Secure WebSocket)" << std::endl;
            
            // Create SSL context
            auto ssl_ctx = create_ssl_context(opts.cert_path, opts.key_path);
            if (!ssl_ctx) {
                return 1;
            }
            
            // Create SSL WebSocket server
            auto ws_server_ptr = std::make_shared<ws::ssl_server>(io_context, opts.port, *ssl_ctx);
            
            // Setup handlers for SSL connections
            setup_tls_server(ws_server_ptr);
            
            std::cout << "Server ready at wss://localhost:" << opts.port << std::endl;
            std::cout << "Press Ctrl+C to stop" << std::endl;
            
            // Begin accepting connections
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
            
        } else {
            // Non-TLS mode (existing code)
            std::cout << "Mode: WS (Non-secure WebSocket)" << std::endl;
            
            // Create WebSocket server - single instance handles all connections
            auto ws_server_ptr = std::make_shared<ws::server>(io_context, opts.port);
            
            // Setup handlers for non-TLS connections
            setup_non_tls_server(ws_server_ptr);
            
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
        }
        
    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}