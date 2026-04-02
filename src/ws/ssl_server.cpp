#include "ssl_server.hpp"
#include <iostream>
#include <system_error>

namespace streaming {
namespace ws {

ssl_server::ssl_server(asio::io_context& io_context, unsigned short port, asio::ssl::context& ssl_context)
    : acceptor_(io_context, asio::ip::tcp::endpoint(asio::ip::tcp::v4(), port))
    , ssl_context_(ssl_context)
{
    // Set listen backlog to support high connection rates
    asio::error_code ec;
    acceptor_.listen(asio::socket_base::max_listen_connections, ec);
    if (ec) {
        std::cerr << "[ERROR] Failed to set listen backlog: " << ec.message() << std::endl;
    } else {
        std::cout << "[DEBUG] SSL Server listen backlog set to max ("
                  << asio::socket_base::max_listen_connections << ")" << std::endl;
    }
    
    // Enable SO_REUSEADDR to allow quick restart after shutdown
    acceptor_.set_option(asio::ip::tcp::acceptor::reuse_address(true), ec);
    if (ec) {
        std::cerr << "[ERROR] Failed to set SO_REUSEADDR: " << ec.message() << std::endl;
    }
}

ssl_server::~ssl_server() {
    std::unique_lock lock(connections_mutex_);
    connections_.clear();
}

void ssl_server::start() {
    do_accept();
}

void ssl_server::do_accept() {
    acceptor_.async_accept(
        [this](std::error_code ec, asio::ip::tcp::socket socket) {
            if (ec) {
                std::cerr << "[ERROR] SSL async_accept failed: " << ec.message()
                          << " (code: " << ec.value() << ")" << std::endl;
                // Continue accepting even on error
                do_accept();
                return;
            }
            
            // Create SSL stream with the accepted socket
            asio::ssl::stream<asio::ip::tcp::socket> ssl_stream(
                std::move(socket), ssl_context_);
            
            handle_accept(ec, std::move(ssl_stream));
            do_accept();
        });
}

void ssl_server::handle_accept(std::error_code ec, asio::ssl::stream<asio::ip::tcp::socket> socket) {
    (void)ec;  // Unused - errors are handled in do_accept lambda
    auto conn = std::make_shared<ssl_connection>(std::move(socket), *this);
    
    conn->set_message_handler([this](connection_ptr c, const std::string& msg) {
        if (message_handler_) {
            message_handler_(c, msg);
        }
    });
    
    conn->set_close_handler([this](connection_ptr c) {
        remove_connection(c->id());
        if (disconnect_handler_) {
            disconnect_handler_(c);
        }
    });
    
    add_connection(conn);
    conn->start();
}

void ssl_server::on_handshake_complete(connection_ptr conn) {
    // Called by ssl_connection after successful WebSocket handshake
    if (connect_handler_) {
        connect_handler_(conn);
    }
}

void ssl_server::add_connection(connection_ptr conn) {
    std::unique_lock lock(connections_mutex_);
    connections_[conn->id()] = conn;
}

void ssl_server::remove_connection(const std::string& id) {
    std::unique_lock lock(connections_mutex_);
    connections_.erase(id);
}

void ssl_server::broadcast(const std::string& message) {
    std::shared_lock lock(connections_mutex_);
    for (auto& [id, conn] : connections_) {
        conn->send(message);
    }
}

void ssl_server::send_to(const std::string& connection_id, const std::string& message) {
    std::shared_lock lock(connections_mutex_);
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        it->second->send(message);
    }
}

void ssl_server::close_connection(const std::string& connection_id) {
    std::shared_lock lock(connections_mutex_);
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        it->second->close();
    }
}

size_t ssl_server::connection_count() const {
    std::shared_lock lock(connections_mutex_);
    return connections_.size();
}

} // namespace ws
} // namespace streaming