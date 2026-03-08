#ifndef WS_SERVER_HPP
#define WS_SERVER_HPP

#include <asio.hpp>
#include <memory>
#include <unordered_map>
#include <string>
#include <functional>
#include "connection.hpp"

namespace streaming {
namespace ws {

class server {
public:
    using connection_ptr = std::shared_ptr<connection>;
    using message_handler = std::function<void(connection_ptr, const std::string&)>;
    
    server(asio::io_context& io_context, unsigned short port);
    ~server();
    
    // Uruchom serwer
    void start();
    
    // Broadcast do wszystkich połączeń
    void broadcast(const std::string& message);
    
    // Wyślij do konkretnego połączenia
    void send_to(const std::string& connection_id, const std::string& message);
    
    // Zamknij połączenie
    void close_connection(const std::string& connection_id);
    
    // Ustaw handlery
    void set_message_handler(message_handler handler) { message_handler_ = handler; }
    void set_connect_handler(std::function<void(connection_ptr)> handler) { connect_handler_ = handler; }
    void set_disconnect_handler(std::function<void(connection_ptr)> handler) { disconnect_handler_ = handler; }
    
    // Liczba aktywnych połączeń
    size_t connection_count() const { return connections_.size(); }
    
private:
    void do_accept();
    void handle_accept(std::error_code ec, asio::ip::tcp::socket socket);
    void add_connection(connection_ptr conn);
    void remove_connection(const std::string& id);
    
    // Called by connection when handshake is complete
    void on_handshake_complete(connection_ptr conn);
    
    asio::ip::tcp::acceptor acceptor_;
    std::unordered_map<std::string, connection_ptr> connections_;
    
    message_handler message_handler_;
    std::function<void(connection_ptr)> connect_handler_;
    std::function<void(connection_ptr)> disconnect_handler_;
    
    friend class connection;
};

} // namespace ws
} // namespace streaming

#endif // WS_SERVER_HPP