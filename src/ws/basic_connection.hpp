#ifndef WS_BASIC_CONNECTION_HPP
#define WS_BASIC_CONNECTION_HPP

// Unified WebSocket connection template for both TLS and non-TLS
// Eliminates ~1800 lines of code duplication between connection and ssl_connection
// Uses if constexpr to handle TLS-specific operations

#include <asio.hpp>
#include <asio/ssl.hpp>
#include <memory>
#include <string>
#include <functional>
#include <vector>
#include <deque>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <mutex>
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <zlib.h>
#include <type_traits>

#include "frame.hpp"

// Forward declarations
namespace streaming {
namespace ws {
    template<typename, typename> class basic_server;
}
}

std::string generate_session_id();

// Connection lifecycle per RFC 6455 - states mirror WebSocket protocol phases
enum class connection_state {
    connecting,  // TCP established, awaiting HTTP upgrade
    open,        // Handshake complete, ready for frames
    closing,     // Close frame sent/received, awaiting confirmation
    closed       // Connection terminated
};

// Trait to detect SSL socket type
template<typename Socket>
struct is_ssl_socket : std::false_type {};

template<>
struct is_ssl_socket<asio::ssl::stream<asio::ip::tcp::socket>> : std::true_type {};

// Helper type alias for socket types
using plain_socket = asio::ip::tcp::socket;
using ssl_socket = asio::ssl::stream<asio::ip::tcp::socket>;

namespace streaming {
namespace ws {

// Helper functions for WebSocket handshake (static inline for header-only usage)

static inline std::string to_lower(const std::string& str) {
    std::string result = str;
    for (char& c : result) c = std::tolower(c);
    return result;
}

static inline std::string base64_encode(const unsigned char* data, size_t len) {
    BIO* bio = BIO_new(BIO_s_mem());
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    BIO_push(b64, bio);
    
    BIO_write(b64, data, len);
    BIO_flush(b64);
    
    BUF_MEM* buffer_ptr;
    BIO_get_mem_ptr(b64, &buffer_ptr);
    
    std::string result(buffer_ptr->data, buffer_ptr->length);
    BIO_free_all(b64);
    
    return result;
}

// WebSocket handshake uses SHA1 + Base64 per RFC 6455 section 4.2.2
static inline std::string compute_websocket_accept(const std::string& key) {
    const std::string magic = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string combined = key + magic;
    
    unsigned char sha1_hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char*>(combined.c_str()), combined.length(), sha1_hash);
    
    return base64_encode(sha1_hash, SHA_DIGEST_LENGTH);
}

struct simple_request {
    std::string method;
    std::string path;
    std::string version;
    std::map<std::string, std::string> headers;
};

static inline std::optional<simple_request> parse_handshake_request(const std::string& raw_data) {
    simple_request req;
    
    size_t pos = 0;
    size_t line_end = raw_data.find("\r\n");
    if (line_end == std::string::npos) return std::nullopt;
    
    std::string request_line = raw_data.substr(0, line_end);
    pos = line_end + 2;
    
    size_t space1 = request_line.find(' ');
    if (space1 == std::string::npos) return std::nullopt;
    size_t space2 = request_line.find(' ', space1 + 1);
    if (space2 == std::string::npos) return std::nullopt;
    
    req.method = request_line.substr(0, space1);
    req.path = request_line.substr(space1 + 1, space2 - space1 - 1);
    req.version = request_line.substr(space2 + 1);
    
    while (pos < raw_data.length()) {
        line_end = raw_data.find("\r\n", pos);
        if (line_end == std::string::npos) break;
        
        std::string line = raw_data.substr(pos, line_end - pos);
        pos = line_end + 2;
        
        if (line.empty()) break;
        
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string name = to_lower(line.substr(0, colon));
            std::string value = line.substr(colon + 1);
            
            size_t value_start = value.find_first_not_of(" \t");
            if (value_start != std::string::npos) {
                value = value.substr(value_start);
            }
            
            req.headers[name] = value;
        }
    }
    
    return req;
}

static inline std::string create_handshake_response(const std::string& accept_key, bool enable_compression) {
    std::ostringstream oss;
    oss << "HTTP/1.1 101 Switching Protocols\r\n";
    oss << "Upgrade: websocket\r\n";
    oss << "Connection: Upgrade\r\n";
    oss << "Sec-WebSocket-Accept: " << accept_key << "\r\n";
    if (enable_compression) {
        // client_no_context_takeout prevents compression state mismatch
        oss << "Sec-WebSocket-Extensions: permessage-deflate; client_no_context_takeover\r\n";
    }
    oss << "\r\n";
    return oss.str();
}

// Unified connection template
// SocketType can be asio::ip::tcp::socket (plain) or asio::ssl::stream<asio::ip::tcp::socket> (TLS)
// ServerType is the server class that owns this connection
template<typename SocketType, typename ServerType>
class basic_connection : public std::enable_shared_from_this<basic_connection<SocketType, ServerType>> {
public:
    using socket_type = SocketType;
    using server_type = ServerType;
    using self_type = basic_connection<SocketType, ServerType>;
    using ptr = std::shared_ptr<self_type>;
    
    using message_handler = std::function<void(ptr, const std::string&)>;
    using binary_handler = std::function<void(ptr, const std::vector<uint8_t>&)>;
    using close_handler = std::function<void(ptr)>;
    
    // Constructor for plain socket
    template<typename S = SocketType, typename = std::enable_if_t<std::is_same_v<S, plain_socket>>>
    basic_connection(plain_socket socket, ServerType& parent)
        : socket_(std::move(socket))
        , strand_(asio::make_strand(socket_.get_executor()))
        , server_(parent)
        , id_(generate_session_id())
        , read_buffer_(4096)
    {
    }
    
    // Constructor for SSL socket
    template<typename S = SocketType, typename = std::enable_if_t<std::is_same_v<S, ssl_socket>>>
    basic_connection(ssl_socket socket, ServerType& parent)
        : socket_(std::move(socket))
        , strand_(asio::make_strand(socket_.get_executor()))
        , server_(parent)
        , id_(generate_session_id())
        , read_buffer_(4096)
    {
    }
    
    ~basic_connection() {
        cleanup_compression();
        if (state_ != connection_state::closed) {
            state_ = connection_state::closed;
        }
    }
    
    // Entry point - begins handshake sequence
    void start() {
        if constexpr (is_ssl_socket<SocketType>::value) {
            do_ssl_handshake();
        } else {
            do_handshake();
        }
    }
    
    // Queue text message for async delivery
    void send(const std::string& message) {
        if (state_ != connection_state::open) {
            return;
        }
        
        // Post to strand for thread-safe queue access
        auto self = this->shared_from_this();
        asio::post(strand_, [this, self, message]() {
            if (state_ != connection_state::open) return;
            frame f = frame_parser::create_text_frame(message);
            send_frame_internal(f);
        });
    }
    
    // Queue binary message for async delivery
    void send_binary(const std::vector<uint8_t>& data) {
        if (state_ != connection_state::open) {
            return;
        }
        
        // Post to strand for thread-safe queue access
        auto self = this->shared_from_this();
        asio::post(strand_, [this, self, data]() {
            if (state_ != connection_state::open) return;
            frame f = frame_parser::create_binary_frame(data);
            send_frame_internal(f);
        });
    }
    
    // Initiate close handshake per RFC 6455 section 5.5.1
    void close(uint16_t code = 1000, const std::string& reason = "") {
        if (state_ == connection_state::closed || state_ == connection_state::closing) {
            return;
        }
        
        // Post to strand for thread-safe state and queue access
        auto self = this->shared_from_this();
        asio::post(strand_, [this, self, code, reason]() {
            if (state_ == connection_state::closed || state_ == connection_state::closing) return;
            state_ = connection_state::closing;
            frame f = frame_parser::create_close_frame(code, reason);
            send_frame_internal(f);
        });
    }
    
    const std::string& id() const { return id_; }
    connection_state state() const { return state_; }
    bool binary_mode() const { return binary_mode_; }
    void set_binary_mode(bool mode) { binary_mode_ = mode; }
    
    // Handler registration - allows external logic to process messages
    void set_message_handler(message_handler handler) { message_handler_ = handler; }
    void set_binary_handler(binary_handler handler) { binary_handler_ = handler; }
    void set_close_handler(close_handler handler) { close_handler_ = handler; }
    
private:
    // ==================== SSL Handshake (TLS only) ====================
    // TLS handshake must complete BEFORE WebSocket handshake
    void do_ssl_handshake() {
        static_assert(is_ssl_socket<SocketType>::value, "do_ssl_handshake only for SSL sockets");
        
        auto self = this->shared_from_this();
        socket_.async_handshake(asio::ssl::stream_base::server,
            asio::bind_executor(strand_,
                [this, self](std::error_code ec) {
                    if (ec) {
                        std::cerr << "[ERROR] SSL handshake failed for " << id_ 
                                  << ": " << ec.message() << std::endl;
                        state_ = connection_state::closed;
                        return;
                    }
                    
                    // SSL handshake complete - now do WebSocket handshake
                    // state_ remains 'connecting' until WebSocket handshake completes
                    do_handshake();
                }));
    }
    
    // ==================== WebSocket Handshake ====================
    // HTTP upgrade handshake per RFC 6455 section 4
    void do_handshake() {
        auto self = this->shared_from_this();
        socket_.async_read_some(asio::buffer(read_buffer_),
            asio::bind_executor(strand_,
                [this, self](std::error_code ec, size_t bytes_transferred) {
                    if (ec) {
                        state_ = connection_state::closed;
                        return;
                    }
                    
                    std::string request_data(reinterpret_cast<char*>(read_buffer_.data()), bytes_transferred);
                    perform_handshake_async(request_data);
                }));
    }
    
    void perform_handshake_async(const std::string& request_data) {
        auto req = parse_handshake_request(request_data);
        if (!req) {
            state_ = connection_state::closed;
            return;
        }
        
        auto upgrade_it = req->headers.find("upgrade");
        auto connection_it = req->headers.find("connection");
        auto ws_key_it = req->headers.find("sec-websocket-key");
        
        bool enable_compression = false;
        auto ws_extensions_it = req->headers.find("sec-websocket-extensions");
        if (ws_extensions_it != req->headers.end()) {
            std::string ext_value = to_lower(ws_extensions_it->second);
            if (ext_value.find("permessage-deflate") != std::string::npos) {
                enable_compression = true;
            }
        }
        
        if (upgrade_it == req->headers.end() ||
            connection_it == req->headers.end() ||
            ws_key_it == req->headers.end()) {
            state_ = connection_state::closed;
            return;
        }
        
        std::string upgrade = to_lower(upgrade_it->second);
        
        if (upgrade != "websocket") {
            state_ = connection_state::closed;
            return;
        }
        
        std::string accept_key = compute_websocket_accept(ws_key_it->second);
        std::string response = create_handshake_response(accept_key, enable_compression);
        
        // Async write - non-blocking handshake response
        auto self = this->shared_from_this();
        asio::async_write(socket_, asio::buffer(response),
            asio::bind_executor(strand_,
                [this, self, enable_compression](std::error_code ec, size_t /*bytes*/) {
                    if (ec) {
                        state_ = connection_state::closed;
                        return;
                    }
                    
                    if (enable_compression) {
                        init_compression();
                    }
                    
                    // Handshake complete - connection is now open
                    state_ = connection_state::open;
                    server_.on_handshake_complete(self);
                    do_read();
                }));
    }
    
    // ==================== Read Loop ====================
    void do_read() {
        auto self = this->shared_from_this();
        socket_.async_read_some(asio::buffer(read_buffer_),
            asio::bind_executor(strand_,
                [this, self](std::error_code ec, size_t bytes_transferred) {
                    if (ec) {
                        state_ = connection_state::closed;
                        if (close_handler_) {
                            close_handler_(self);
                        }
                        return;
                    }
                    
                    handle_read(ec, bytes_transferred);
                }));
    }
    
    void handle_read(std::error_code ec, size_t bytes_transferred) {
        if (ec) {
            state_ = connection_state::closed;
            return;
        }
        
        frame_buffer_.insert(frame_buffer_.end(),
                             read_buffer_.begin(),
                             read_buffer_.begin() + bytes_transferred);
        
        while (!frame_buffer_.empty()) {
            auto f = frame_parser::parse(frame_buffer_.data(), frame_buffer_.size());
            
            if (!f) {
                break;
            }
            
            // Note: masked parameter is critical for correct buffer consumption
            size_t consumed = frame_parser::frame_size(f->payload_len, f->mask);
            frame_buffer_.erase(frame_buffer_.begin(), frame_buffer_.begin() + consumed);
            
            handle_frame(*f);
        }
        
        if (state_ == connection_state::open) {
            do_read();
        }
    }
    
    // ==================== Frame Handling ====================
    void handle_frame(const frame& f) {
        switch (f.op) {
            case opcode::text: {
                std::vector<uint8_t> payload = f.payload;
                if (f.rsv1 && f.payload_len > 0) {
                    payload = decompress_frame(f.payload.data(), f.payload.size());
                }
                
                std::string message(payload.begin(), payload.end());
                if (message_handler_) {
                    message_handler_(this->shared_from_this(), message);
                }
                break;
            }
            
            case opcode::binary: {
                std::vector<uint8_t> payload = f.payload;
                if (f.rsv1 && f.payload_len > 0) {
                    payload = decompress_frame(f.payload.data(), f.payload.size());
                }
                
                if (binary_handler_) {
                    binary_handler_(this->shared_from_this(), payload);
                }
                break;
            }
            
            case opcode::close: {
                if (state_ == connection_state::closing) {
                    state_ = connection_state::closed;
                } else {
                    close();
                }
                break;
            }
            
            case opcode::ping: {
                frame pong = frame_parser::create_pong_frame();
                send_frame_internal(pong);
                break;
            }
            
            default:
                break;
        }
    }
    
    // ==================== Write Operations ====================
    void send_frame_internal(const frame& f) {
        // Must be called within strand context
        auto data = frame_parser::serialize(f);
        
        // Add to write queue
        bool write_in_progress = !write_queue_.empty();
        write_queue_.push_back(std::move(data));
        
        // If no write in progress, start writing
        if (!write_in_progress) {
            do_write();
        }
    }
    
    void do_write() {
        auto self = this->shared_from_this();
        asio::async_write(socket_, asio::buffer(write_queue_.front()),
            asio::bind_executor(strand_,
                [this, self](std::error_code ec, std::size_t /*bytes*/) {
                    if (ec) {
                        state_ = connection_state::closed;
                        return;
                    }
                    
                    // Remove sent message from queue
                    write_queue_.pop_front();
                    
                    // If queue not empty, continue writing
                    if (!write_queue_.empty()) {
                        do_write();
                    }
                }));
    }
    
    // ==================== Per-message Deflate ====================
    void init_compression() {
        inflate_stream_.zalloc = Z_NULL;
        inflate_stream_.zfree = Z_NULL;
        inflate_stream_.opaque = Z_NULL;
        
        // -15 = raw deflate without zlib/gzip header (WebSocket permessage-deflate requirement)
        int ret = inflateInit2(&inflate_stream_, -15);
        if (ret != Z_OK) {
            compression_enabled_ = false;
            return;
        }
        
        compression_enabled_ = true;
    }
    
    void cleanup_compression() {
        if (compression_enabled_) {
            inflateEnd(&inflate_stream_);
            compression_enabled_ = false;
        }
    }
    
    std::vector<uint8_t> decompress_frame(const uint8_t* data, size_t len) {
        if (!compression_enabled_) {
            return std::vector<uint8_t>(data, data + len);
        }
        
        // inflateReset clears state between messages - prevents "invalid distance too far back" errors
        inflateReset(&inflate_stream_);
        
        inflate_stream_.next_in = const_cast<uint8_t*>(data);
        inflate_stream_.avail_in = len;
        
        std::vector<uint8_t> output;
        uint8_t buffer[4096];
        
        do {
            inflate_stream_.next_out = buffer;
            inflate_stream_.avail_out = sizeof(buffer);
            
            int ret = inflate(&inflate_stream_, Z_SYNC_FLUSH);
            
            if (ret != Z_OK && ret != Z_STREAM_END) {
                inflateReset(&inflate_stream_);
                return std::vector<uint8_t>(data, data + len);
            }
            
            size_t written = sizeof(buffer) - inflate_stream_.avail_out;
            output.insert(output.end(), buffer, buffer + written);
            
        } while (inflate_stream_.avail_out == 0);
        
        return output;
    }
    
    // ==================== Member Variables ====================
    SocketType socket_;
    asio::strand<asio::any_io_executor> strand_;
    ServerType& server_;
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
};

// Type aliases for backward compatibility
// Note: These require the server types to be defined first

} // namespace ws
} // namespace streaming

// Session ID generator (defined once, shared by all connection types)
inline std::string generate_session_id() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::mutex gen_mutex;  // Thread-safety for mt19937
    static const char* chars = "abcdefghijklmnopqrstuvwxyz0123456789";
    
    std::string id;
    {
        std::lock_guard<std::mutex> lock(gen_mutex);
        std::uniform_int_distribution<> dis(0, 35);
        for (int i = 0; i < 8; ++i) {
            id += chars[dis(gen)];
        }
    }
    return id;
}

#endif // WS_BASIC_CONNECTION_HPP