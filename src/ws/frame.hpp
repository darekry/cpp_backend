#ifndef WS_FRAME_HPP
#define WS_FRAME_HPP

#include <cstdint>
#include <vector>
#include <string>
#include <optional>

namespace streaming {
namespace ws {

// WebSocket opcodes per RFC 6455 section 5.2
enum class opcode : uint8_t {
    continuation = 0x0,  // Continuation frame for fragmented messages
    text = 0x1,          // UTF-8 text data (used for JSON messages)
    binary = 0x2,        // Binary data (not used in this project)
    close = 0x8,         // Connection close handshake
    ping = 0x9,          // Keepalive ping (requires pong response)
    pong = 0xA           // Keepalive pong response
};

// WebSocket frame structure per RFC 6455 section 5.2
// Supports both masked (client→server) and unmasked (server→client) frames
struct frame {
    bool fin = true;      // Final frame in message (fragmentation not supported)
    bool rsv1 = false;    // RSV1 bit set when permessage-deflate compression is used
    opcode op = opcode::text;
    bool mask = false;    // Client frames must be masked per RFC 6455
    uint64_t payload_len = 0;
    uint32_t masking_key = 0;  // XOR key for payload obfuscation
    std::vector<uint8_t> payload;
};

// Frame parser following RFC 6455 binary framing format
class frame_parser {
public:
    // Parse raw bytes into frame structure
    // Returns nullopt if incomplete or invalid frame
    static std::optional<frame> parse(const uint8_t* data, size_t len);
    
    // Serialize frame to wire format
    // Server frames are unmasked, client frames should be masked
    static std::vector<uint8_t> serialize(const frame& f, bool mask = false, uint32_t mask_key = 0);
    
    // Factory methods for common frame types
    static frame create_text_frame(const std::string& text);
    static frame create_binary_frame(const std::vector<uint8_t>& data);
    static frame create_close_frame(uint16_t code = 1000, const std::string& reason = "");
    static frame create_ping_frame();
    static frame create_pong_frame();
    
    // Calculate wire size for buffer allocation
    // Masked frames include 4 extra bytes for masking key
    static size_t frame_size(uint64_t payload_len, bool masked = false);
    
private:
    // Apply XOR masking per RFC 6455 section 5.3
    static void apply_mask(uint8_t* data, size_t len, uint32_t mask);
};

} // namespace ws
} // namespace streaming

#endif // WS_FRAME_HPP