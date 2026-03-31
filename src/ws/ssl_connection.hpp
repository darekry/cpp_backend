#ifndef WS_SSL_CONNECTION_HPP
#define WS_SSL_CONNECTION_HPP

#include <asio.hpp>
#include <asio/ssl.hpp>
#include <memory>
#include <string>
#include <functional>
#include <vector>
#include <deque>
#include "frame.hpp"
#include "connection.hpp"  // For connection_state enum
#include <zlib.h>

namespace streaming {
namespace ws {

class ssl_server;

// Reuse connection_state enum from connection.hpp

// SSL WebSocket connection - same lifecycle as regular connection but with TLS
// Uses asio::ssl::stream<asio::ip::tcp::socket> instead of plain socket
class ssl_connection : public std::enable_shared_from_this<ssl_connection> {
public:
    using message_handler = std::function<void(std::shared_ptr<ssl_connection>, const std::string&)>;
    using binary_handler = std::function<void(std::shared_ptr<ssl_connection>, const std::vector<uint8_t>&)>;
    using close_handler = std::function<void(std::shared_ptr<ssl_connection>)>;
    
    using socket_type = asio::ssl::stream<asio::ip::tcp::socket>;
    
    ssl_connection(socket_type socket, ssl_server& parent);
    ~ssl_connection();
    
    // Entry point - begins TLS handshake then WebSocket handshake
    void start();
    
    // Queue text message for async delivery
    void send(const std::string& message);
    
    // Queue binary message for async delivery
    void send_binary(const std::vector<uint8_t>& data);
    
    // Initiate close handshake per RFC 6455 section 5.5.1
    void close(uint16_t code = 1000, const std::string& reason = "");
    
    const std::string& id() const { return id_; }
    bool binary_mode() const { return binary_mode_; }
    void set_binary_mode(bool mode) { binary_mode_ = mode; }
    
    // Handler registration
    void set_message_handler(message_handler handler) { message_handler_ = handler; }
    void set_binary_handler(binary_handler handler) { binary_handler_ = handler; }
    void set_close_handler(close_handler handler) { close_handler_ = handler; }
    
private:
    // TLS handshake - must complete before WebSocket handshake
    void do_ssl_handshake();
    
    // HTTP upgrade handshake per RFC 6455 section 4
    void do_handshake();
    void perform_handshake_async(const std::string& request_data);
    
    // Async read loop
    void do_read();
    void handle_read(std::error_code ec, size_t bytes_transferred);
    
    // Frame dispatch
    void handle_frame(const frame& f);
    
    // Async write with queue
    void do_write();
    
    // Frame serialization
    void send_frame_internal(const frame& f);
    
    socket_type socket_;
    asio::strand<asio::any_io_executor> strand_;
    ssl_server& server_;
    std::string id_;
    connection_state state_ = connection_state::connecting;
    
    std::vector<uint8_t> read_buffer_;
    std::vector<uint8_t> frame_buffer_;
    std::deque<std::vector<uint8_t>> write_queue_;
    
    message_handler message_handler_;
    binary_handler binary_handler_;
    close_handler close_handler_;
    
    bool binary_mode_ = false;
    
    // Per-message deflate (same as regular connection)
    z_stream inflate_stream_;
    bool compression_enabled_ = false;
    
    void init_compression();
    void cleanup_compression();
    std::vector<uint8_t> decompress_frame(const uint8_t* data, size_t len);
};

} // namespace ws
} // namespace streaming

#endif // WS_SSL_CONNECTION_HPP