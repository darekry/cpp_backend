#ifndef WS_SERVER_HPP
#define WS_SERVER_HPP

#include <asio.hpp>
#include <memory>
#include <unordered_map>
#include <string>
#include <functional>
#include <shared_mutex>

namespace streaming {
namespace ws {

// Forward declaration for friend declaration
template<typename, typename> class basic_connection;
class server;

} // namespace ws
} // namespace streaming

#include "connection.hpp"

namespace streaming {
namespace ws {

// WebSocket server managing multiple concurrent connections
// Uses ASIO async accept for scalable connection handling
// Thread-safe: connections_ protected by shared_mutex for multi-threaded io_context
class server {
public:
    using connection_ptr = std::shared_ptr<connection>;
    using message_handler = std::function<void(connection_ptr, const std::string&)>;
    
    server(asio::io_context& io_context, unsigned short port);
    ~server();
    
    // Start accepting connections
    void start();
    
    // Send to all connected clients - useful for broadcast notifications
    void broadcast(const std::string& message);
    
    // Send to specific connection by ID
    void send_to(const std::string& connection_id, const std::string& message);
    
    // Initiate close handshake for specific connection
    void close_connection(const std::string& connection_id);
    
    // Handler registration for application-level logic
    void set_message_handler(message_handler handler) { message_handler_ = handler; }
    void set_connect_handler(std::function<void(connection_ptr)> handler) { connect_handler_ = handler; }
    void set_disconnect_handler(std::function<void(connection_ptr)> handler) { disconnect_handler_ = handler; }
    
    size_t connection_count() const;
    
private:
    void do_accept();
    void handle_accept(std::error_code ec, asio::ip::tcp::socket socket);
    void add_connection(connection_ptr conn);
    void remove_connection(const std::string& id);
    
    // Called by connection after successful WebSocket handshake
    // Ensures connect_handler runs only after connection is ready for messages
    void on_handshake_complete(connection_ptr conn);
    
    asio::ip::tcp::acceptor acceptor_;
    mutable std::shared_mutex connections_mutex_;
    std::unordered_map<std::string, connection_ptr> connections_;
    
    message_handler message_handler_;
    std::function<void(connection_ptr)> connect_handler_;
    std::function<void(connection_ptr)> disconnect_handler_;
    
    // Friend declaration for basic_connection template specialization
    friend class basic_connection<asio::ip::tcp::socket, server>;
};

} // namespace ws
} // namespace streaming

#endif // WS_SERVER_HPP