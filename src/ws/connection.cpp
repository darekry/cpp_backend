#include "connection.hpp"
#include "server.hpp"
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>

namespace streaming {
namespace ws {

// Helper functions for WebSocket handshake (previously in http module)
namespace {

std::string to_lower(const std::string& str) {
    std::string result = str;
    for (char& c : result) c = std::tolower(c);
    return result;
}

std::string base64_encode(const unsigned char* data, size_t len) {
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

std::string compute_websocket_accept(const std::string& key) {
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

std::optional<simple_request> parse_handshake_request(const std::string& raw_data) {
    simple_request req;
    
    size_t pos = 0;
    size_t line_end = raw_data.find("\r\n");
    if (line_end == std::string::npos) return std::nullopt;
    
    // Parse request line
    std::string request_line = raw_data.substr(0, line_end);
    pos = line_end + 2;
    
    size_t space1 = request_line.find(' ');
    if (space1 == std::string::npos) return std::nullopt;
    size_t space2 = request_line.find(' ', space1 + 1);
    if (space2 == std::string::npos) return std::nullopt;
    
    req.method = request_line.substr(0, space1);
    req.path = request_line.substr(space1 + 1, space2 - space1 - 1);
    req.version = request_line.substr(space2 + 1);
    
    // Parse headers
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
            
            // Trim leading whitespace from value
            size_t value_start = value.find_first_not_of(" \t");
            if (value_start != std::string::npos) {
                value = value.substr(value_start);
            }
            
            req.headers[name] = value;
        }
    }
    
    return req;
}

std::string create_handshake_response(const std::string& accept_key, bool enable_compression) {
    std::ostringstream oss;
    oss << "HTTP/1.1 101 Switching Protocols\r\n";
    oss << "Upgrade: websocket\r\n";
    oss << "Connection: Upgrade\r\n";
    oss << "Sec-WebSocket-Accept: " << accept_key << "\r\n";
    if (enable_compression) {
        // CRITICAL: Add client_no_context_takeover to prevent context takeover
        // Without this, browser reuses compression state between messages,
        // but our server uses inflateReset() which clears state.
        // This mismatch causes "invalid distance too far back" errors.
        oss << "Sec-WebSocket-Extensions: permessage-deflate; client_no_context_takeover\r\n";
        std::cout << "[DEBUG] *** HANDSHAKE RESPONSE: permessage-deflate; client_no_context_takeover ***" << std::endl;
    }
    oss << "\r\n";
    return oss.str();
}

} // anonymous namespace

connection::connection(asio::ip::tcp::socket socket, server& parent)
    : socket_(std::move(socket))
    , server_(parent)
    , id_(generate_session_id())
    , read_buffer_(4096)
{
}

connection::~connection() {
    cleanup_compression();
    if (state_ != connection_state::closed) {
        state_ = connection_state::closed;
    }
}

void connection::start() {
    do_handshake();
}

void connection::send(const std::string& message) {
    if (state_ != connection_state::open) {
        return;
    }
    
    frame f = frame_parser::create_text_frame(message);
    send_frame(f);
}

void connection::close(uint16_t code, const std::string& reason) {
    if (state_ == connection_state::closed || state_ == connection_state::closing) {
        return;
    }
    
    state_ = connection_state::closing;
    
    frame f = frame_parser::create_close_frame(code, reason);
    send_frame(f);
}

void connection::do_handshake() {
    auto self = shared_from_this();
    socket_.async_read_some(asio::buffer(read_buffer_),
        [this, self](std::error_code ec, size_t bytes_transferred) {
            if (ec) {
                state_ = connection_state::closed;
                return;
            }
            
            std::string request_data(reinterpret_cast<char*>(read_buffer_.data()), bytes_transferred);
            
            if (perform_handshake(request_data)) {
                state_ = connection_state::open;
                
                // Notify server that handshake is complete - NOW connection is ready
                server_.on_handshake_complete(self);
                
                do_read();
            } else {
                state_ = connection_state::closed;
            }
        });
}

bool connection::perform_handshake(const std::string& request_data) {
    std::cout << "[DEBUG] === HANDSHAKE REQUEST ===" << std::endl;
    std::cout << "[DEBUG] Raw request:\n" << request_data << std::endl;
    
    // Parse HTTP request
    auto req = parse_handshake_request(request_data);
    if (!req) {
        std::cout << "[DEBUG] FAILED to parse handshake request!" << std::endl;
        return false;
    }
    
    // Log all headers
    std::cout << "[DEBUG] Parsed headers:" << std::endl;
    for (const auto& h : req->headers) {
        std::cout << "[DEBUG]   " << h.first << ": " << h.second << std::endl;
    }
    
    // Check for WebSocket upgrade
    auto upgrade_it = req->headers.find("upgrade");
    auto connection_it = req->headers.find("connection");
    auto ws_key_it = req->headers.find("sec-websocket-key");
    
    // Check for Sec-WebSocket-Extensions header (compression)
    bool enable_compression = false;
    auto ws_extensions_it = req->headers.find("sec-websocket-extensions");
    if (ws_extensions_it != req->headers.end()) {
        std::string ext_value = to_lower(ws_extensions_it->second);
        if (ext_value.find("permessage-deflate") != std::string::npos) {
            std::cout << "[DEBUG] *** BROWSER REQUESTS COMPRESSION: permessage-deflate - ACCEPTING ***" << std::endl;
            enable_compression = true;
        } else {
            std::cout << "[DEBUG] *** BROWSER REQUESTS EXTENSION: " << ws_extensions_it->second << " - NOT SUPPORTED ***" << std::endl;
        }
    }
    
    if (upgrade_it == req->headers.end() ||
        connection_it == req->headers.end() ||
        ws_key_it == req->headers.end()) {
        return false;
    }
    
    // Verify upgrade header
    std::string upgrade = to_lower(upgrade_it->second);
    
    if (upgrade != "websocket") {
        return false;
    }
    
    // Generate accept key
    std::string accept_key = compute_websocket_accept(ws_key_it->second);
    
    // Send handshake response
    std::string response = create_handshake_response(accept_key, enable_compression);
    asio::write(socket_, asio::buffer(response));
    
    // Initialize compression if negotiated
    if (enable_compression) {
        init_compression();
    }
    
    return true;
}

void connection::do_read() {
    auto self = shared_from_this();
    socket_.async_read_some(asio::buffer(read_buffer_),
        [this, self](std::error_code ec, size_t bytes_transferred) {
            if (ec) {
                state_ = connection_state::closed;
                if (close_handler_) {
                    close_handler_(self);
                }
                return;
            }
            
            handle_read(ec, bytes_transferred);
        });
}

void connection::handle_read(std::error_code ec, size_t bytes_transferred) {
    if (ec) {
        state_ = connection_state::closed;
        return;
    }
    
    // Append data to frame buffer
    frame_buffer_.insert(frame_buffer_.end(), 
                         read_buffer_.begin(), 
                         read_buffer_.begin() + bytes_transferred);
    
    // Try to parse frame
    while (!frame_buffer_.empty()) {
        auto f = frame_parser::parse(frame_buffer_.data(), frame_buffer_.size());
        
        if (!f) {
            // Need more data
            break;
        }
        
        // Remove parsed data from buffer
        // Note: Client->Server frames are always masked (RFC 6455)
        size_t consumed = frame_parser::frame_size(f->payload_len, f->mask);
        frame_buffer_.erase(frame_buffer_.begin(), frame_buffer_.begin() + consumed);
        
        // Handle frame
        handle_frame(*f);
    }
    
    // Continue reading
    if (state_ == connection_state::open) {
        do_read();
    }
}

void connection::handle_frame(const frame& f) {
    std::cout << "[DEBUG] handle_frame: op=" << static_cast<int>(f.op)
              << ", fin=" << f.fin
              << ", rsv1=" << f.rsv1
              << ", payload_len=" << f.payload_len << std::endl;
    
    switch (f.op) {
        case opcode::text: {
            // Handle compression if RSV1 is set
            std::vector<uint8_t> payload = f.payload;
            if (f.rsv1 && f.payload_len > 0) {
                payload = decompress_frame(f.payload.data(), f.payload.size());
            }
            
            std::string message(payload.begin(), payload.end());
            std::cout << "[DEBUG] Text message received: " << message << std::endl;
            if (message_handler_) {
                message_handler_(shared_from_this(), message);
            } else {
                std::cout << "[DEBUG] WARNING: message_handler_ is NULL!" << std::endl;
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
            send_frame(pong);
            break;
        }
        
        default:
            break;
    }
}

void connection::send_frame(const frame& f) {
    auto data = frame_parser::serialize(f);
    do_write(data);
}

void connection::do_write(const std::vector<uint8_t>& data) {
    auto self = shared_from_this();
    asio::async_write(socket_, asio::buffer(data),
        [this, self](std::error_code ec, std::size_t /*bytes*/) {
            if (ec) {
                state_ = connection_state::closed;
            }
        });
}

std::string connection::generate_session_id() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 15);
    
    std::stringstream ss;
    ss << std::hex;
    for (int i = 0; i < 16; ++i) {
        ss << dis(gen);
    }
    return ss.str();
}

// ==================== Per-message Deflate ====================

void connection::init_compression() {
    std::cout << "[DEBUG] Initializing permessage-deflate decompression context" << std::endl;
    inflate_stream_.zalloc = Z_NULL;
    inflate_stream_.zfree = Z_NULL;
    inflate_stream_.opaque = Z_NULL;
    
    // -15 = raw deflate (no zlib/gzip header)
    // This is required for WebSocket permessage-deflate
    int ret = inflateInit2(&inflate_stream_, -15);
    if (ret != Z_OK) {
        std::cout << "[DEBUG] inflateInit2 failed: " << ret << std::endl;
        compression_enabled_ = false;
        return;
    }
    
    compression_enabled_ = true;
    std::cout << "[DEBUG] permessage-deflate initialized successfully" << std::endl;
}

void connection::cleanup_compression() {
    if (compression_enabled_) {
        std::cout << "[DEBUG] Cleaning up permessage-deflate context" << std::endl;
        inflateEnd(&inflate_stream_);
        compression_enabled_ = false;
    }
}

std::vector<uint8_t> connection::decompress_frame(const uint8_t* data, size_t len) {
    if (!compression_enabled_) {
        std::cout << "[DEBUG] Compression not enabled, returning raw data" << std::endl;
        return std::vector<uint8_t>(data, data + len);
    }
    
    std::cout << "[DEBUG] ========== DECOMPRESSING FRAME ==========" << std::endl;
    std::cout << "[DEBUG] Compressed payload size: " << len << std::endl;
    
    // DEBUG: Log entire payload in hex
    std::cout << "[DEBUG] Compressed payload (hex): ";
    for (size_t i = 0; i < len && i < 100; ++i) {
        printf("%02X ", data[i]);
    }
    std::cout << std::endl;
    
    // DEBUG: Log last 4 bytes to verify if 0x00 0x00 0xFF 0xFF suffix exists
    if (len >= 4) {
        std::cout << "[DEBUG] Last 4 bytes: "
                  << std::hex << (int)data[len-4] << " "
                  << (int)data[len-3] << " "
                  << (int)data[len-2] << " "
                  << (int)data[len-1] << std::dec << std::endl;
        
        // Check for deflate terminator
        if (data[len-4] == 0x00 && data[len-3] == 0x00 &&
            data[len-2] == 0xFF && data[len-1] == 0xFF) {
            std::cout << "[DEBUG] ✓ Suffix 0x00 0x00 0xFF 0xFF FOUND (deflate terminator)" << std::endl;
        } else {
            std::cout << "[DEBUG] ✗ Suffix 0x00 0x00 0xFF 0xFF NOT FOUND!" << std::endl;
            std::cout << "[DEBUG] This may indicate the browser is NOT using context takeover" << std::endl;
        }
    }
    
    // CRITICAL FIX: Reset inflate state before each new message
    // Without this, the zlib context retains state from previous messages,
    // causing "invalid distance too far back" and "invalid stored block lengths" errors.
    // This effectively disables context takeover, but ensures reliable decompression.
    std::cout << "[DEBUG] Calling inflateReset()..." << std::endl;
    int reset_ret = inflateReset(&inflate_stream_);
    std::cout << "[DEBUG] inflateReset() returned: " << reset_ret << std::endl;
    
    inflate_stream_.next_in = const_cast<uint8_t*>(data);
    inflate_stream_.avail_in = len;
    
    std::vector<uint8_t> output;
    uint8_t buffer[4096];
    
    int inflate_iteration = 0;
    do {
        inflate_iteration++;
        inflate_stream_.next_out = buffer;
        inflate_stream_.avail_out = sizeof(buffer);
        
        std::cout << "[DEBUG] inflate() iteration " << inflate_iteration
                  << ", avail_in=" << inflate_stream_.avail_in << std::endl;
        
        // Z_SYNC_FLUSH is used to flush any pending data
        int ret = inflate(&inflate_stream_, Z_SYNC_FLUSH);
        
        std::cout << "[DEBUG] inflate() returned: " << ret;
        if (ret == Z_OK) std::cout << " (Z_OK)";
        else if (ret == Z_STREAM_END) std::cout << " (Z_STREAM_END)";
        else if (ret == Z_DATA_ERROR) std::cout << " (Z_DATA_ERROR)";
        else if (ret == Z_BUF_ERROR) std::cout << " (Z_BUF_ERROR)";
        std::cout << " msg: " << (inflate_stream_.msg ? inflate_stream_.msg : "null") << std::endl;
        
        if (ret != Z_OK && ret != Z_STREAM_END) {
            std::cout << "[DEBUG] ✗ inflate FAILED! Error: " << ret << " (" << inflate_stream_.msg << ")" << std::endl;
            // Reset stream on error so next message can work
            inflateReset(&inflate_stream_);
            return std::vector<uint8_t>(data, data + len);
        }
        
        size_t written = sizeof(buffer) - inflate_stream_.avail_out;
        output.insert(output.end(), buffer, buffer + written);
        
    } while (inflate_stream_.avail_out == 0);
    
    std::cout << "[DEBUG] ✓ Decompressed successfully! Size: " << output.size() << std::endl;
    std::cout << "[DEBUG] Decompressed text: " << std::string(output.begin(), output.end()) << std::endl;
    std::cout << "[DEBUG] ===========================================" << std::endl;
    return output;
}

} // namespace ws
} // namespace streaming