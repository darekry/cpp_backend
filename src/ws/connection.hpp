#ifndef WS_CONNECTION_HPP
#define WS_CONNECTION_HPP

#include <asio.hpp>
#include <memory>
#include <string>
#include <functional>
#include <vector>
#include <deque>
#include "frame.hpp"
#include <zlib.h>

std::string generate_session_id();
namespace streaming {
    namespace ws {
        
        class server;

// Connection lifecycle per RFC 6455 - states mirror WebSocket protocol phases
enum class connection_state {
    connecting,  // TCP established, awaiting HTTP upgrade
    open,        // Handshake complete, ready for frames
    closing,     // Close frame sent/received, awaiting confirmation
    closed       // Connection terminated
};

// Manages a single WebSocket connection lifetime
// Uses shared_from_this for async operation safety
// Uses strand for thread-safe async operations in multi-threaded io_context
class connection : public std::enable_shared_from_this<connection> {
public:
    using message_handler = std::function<void(std::shared_ptr<connection>, const std::string&)>;
    using binary_handler = std::function<void(std::shared_ptr<connection>, const std::vector<uint8_t>&)>;
    using close_handler = std::function<void(std::shared_ptr<connection>)>;
    
    connection(asio::ip::tcp::socket socket, server& parent);
    ~connection();
    
    // Entry point - begins handshake sequence
    void start();
    
    // Queue text message for async delivery
    void send(const std::string& message);
    
    // Queue binary message for async delivery
    void send_binary(const std::vector<uint8_t>& data);
    
    // Initiate close handshake per RFC 6455 section 5.5.1
    void close(uint16_t code = 1000, const std::string& reason = "");
    
    const std::string& id() const { return id_; }
    connection_state state() const { return state_; }
    bool binary_mode() const { return binary_mode_; }
    void set_binary_mode(bool mode) { binary_mode_ = mode; }
    
    // Handler registration - allows external logic to process messages
    void set_message_handler(message_handler handler) { message_handler_ = handler; }
    void set_binary_handler(binary_handler handler) { binary_handler_ = handler; }
    void set_close_handler(close_handler handler) { close_handler_ = handler; }
    
private:
    // HTTP upgrade handshake per RFC 6455 section 4
    void do_handshake();
    void perform_handshake_async(const std::string& request_data);
    
    // Async read loop - continuously receives frames
    void do_read();
    void handle_read(std::error_code ec, size_t bytes_transferred);
    
    // Frame dispatch based on opcode
    void handle_frame(const frame& f);
    
    // Async write with queue for backpressure
    void do_write();
    
    // Frame serialization and send (internal - must be called within strand)
    void send_frame_internal(const frame& f);
    
    // Random session ID for debugging and session tracking
    
    asio::ip::tcp::socket socket_;
    asio::strand<asio::any_io_executor> strand_;  // Strand for thread-safe async operations
    server& server_;
    std::string id_;
    connection_state state_ = connection_state::connecting;
    
    // Separate buffers for partial reads and frame assembly
    std::vector<uint8_t> read_buffer_;
    std::vector<uint8_t> frame_buffer_;
    
    // Write queue for async write serialization (prevents frame interleaving)
    std::deque<std::vector<uint8_t>> write_queue_;
    
    message_handler message_handler_;
    binary_handler binary_handler_;
    close_handler close_handler_;
    
    // Binary protocol mode - set after LOAD_JS_MODULE
    bool binary_mode_ = false;
    
    // Per-message deflate extension (RFC 7692) - reduces bandwidth for text messages
    z_stream inflate_stream_;          // Decompression context per connection
    bool compression_enabled_ = false; // Negotiated during handshake
    
    void init_compression();           // Setup zlib inflate
    void cleanup_compression();        // Free zlib resources
    std::vector<uint8_t> decompress_frame(const uint8_t* data, size_t len);
};

} // namespace ws
} // namespace streaming

#endif // WS_CONNECTION_HPP