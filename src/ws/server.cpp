#include "server.hpp"
#include <iostream>

namespace streaming {
namespace ws {

server::server(asio::io_context& io_context, unsigned short port)
    : acceptor_(io_context, asio::ip::tcp::endpoint(asio::ip::tcp::v4(), port))
{
}

server::~server() {
    std::unique_lock lock(connections_mutex_);
    connections_.clear();
}

void server::start() {
    do_accept();
}

void server::do_accept() {
    acceptor_.async_accept(
        [this](std::error_code ec, asio::ip::tcp::socket socket) {
            if (!ec) {
                handle_accept(ec, std::move(socket));
            }
            do_accept();
        });
}

void server::handle_accept(std::error_code ec, asio::ip::tcp::socket socket) {
    auto conn = std::make_shared<connection>(std::move(socket), *this);
    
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
    
    // NOTE: connect_handler_ is now called in on_handshake_complete()
    // after the WebSocket handshake is complete, not here!
}

void server::on_handshake_complete(connection_ptr conn) {
    // This is called by connection after successful WebSocket handshake
    // Now the connection state is "open" and we can safely send data
    if (connect_handler_) {
        connect_handler_(conn);
    }
}

void server::add_connection(connection_ptr conn) {
    std::unique_lock lock(connections_mutex_);
    connections_[conn->id()] = conn;
}

void server::remove_connection(const std::string& id) {
    std::unique_lock lock(connections_mutex_);
    connections_.erase(id);
}

void server::broadcast(const std::string& message) {
    std::shared_lock lock(connections_mutex_);
    for (auto& [id, conn] : connections_) {
        conn->send(message);
    }
}

void server::send_to(const std::string& connection_id, const std::string& message) {
    std::shared_lock lock(connections_mutex_);
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        it->second->send(message);
    }
}

void server::close_connection(const std::string& connection_id) {
    std::shared_lock lock(connections_mutex_);
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        it->second->close();
    }
}

size_t server::connection_count() const {
    std::shared_lock lock(connections_mutex_);
    return connections_.size();
}

} // namespace ws
} // namespace streaming