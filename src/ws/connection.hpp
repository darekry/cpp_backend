#ifndef WS_CONNECTION_HPP
#define WS_CONNECTION_HPP

#include <asio.hpp>
#include <memory>
#include <string>
#include <functional>
#include <vector>
#include "frame.hpp"
#include <zlib.h>

namespace streaming {
namespace ws {

// Forward declaration
class server;

// Stan połączenia WebSocket
enum class connection_state {
    connecting,
    open,
    closing,
    closed
};

// Pojedyncze połączenie WebSocket
class connection : public std::enable_shared_from_this<connection> {
public:
    using message_handler = std::function<void(std::shared_ptr<connection>, const std::string&)>;
    using close_handler = std::function<void(std::shared_ptr<connection>)>;
    
    connection(asio::ip::tcp::socket socket, server& parent);
    ~connection();
    
    // Rozpocznij obsługę połączenia
    void start();
    
    // Wyślij wiadomość tekstową
    void send(const std::string& message);
    
    // Zamknij połączenie
    void close(uint16_t code = 1000, const std::string& reason = "");
    
    // Getters
    const std::string& id() const { return id_; }
    connection_state state() const { return state_; }
    
    // Setters dla handlerów
    void set_message_handler(message_handler handler) { message_handler_ = handler; }
    void set_close_handler(close_handler handler) { close_handler_ = handler; }
    
private:
    // Handshake WebSocket
    void do_handshake();
    bool perform_handshake(const std::string& request_data);
    
    // Odczyt danych
    void do_read();
    void handle_read(std::error_code ec, size_t bytes_transferred);
    
    // Obsługa ramki
    void handle_frame(const frame& f);
    
    // Zapis danych
    void do_write(const std::vector<uint8_t>& data);
    
    // Wysłanie ramki
    void send_frame(const frame& f);
    
    // Generowanie ID sesji
    static std::string generate_session_id();
    
    // Składowe
    asio::ip::tcp::socket socket_;
    server& server_;
    std::string id_;
    connection_state state_ = connection_state::connecting;
    
    // Buffers
    std::vector<uint8_t> read_buffer_;
    std::vector<uint8_t> frame_buffer_;
    
    // Handlers
    message_handler message_handler_;
    close_handler close_handler_;
    
    // Per-message deflate (permessage-deflate) compression
    z_stream inflate_stream_;          // Per-connection decompression context
    bool compression_enabled_ = false; // True if permessage-deflate was negotiated
    
    // Compression methods
    void init_compression();           // Initialize zlib inflate context
    void cleanup_compression();        // Cleanup zlib resources
    std::vector<uint8_t> decompress_frame(const uint8_t* data, size_t len);  // Decompress a frame
};

} // namespace ws
} // namespace streaming

#endif // WS_CONNECTION_HPP