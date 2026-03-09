#include "frame.hpp"
#include <cstring>
#include <random>
#include <iostream>

namespace streaming {
namespace ws {

std::optional<frame> frame_parser::parse(const uint8_t* data, size_t len) {
    if (len < 2) {
        return std::nullopt;
    }
    
    frame f;
    
    // First byte layout per RFC 6455 section 5.2: FIN(1), RSV1-3(3), Opcode(4)
    f.fin = (data[0] & 0x80) != 0;
    
    // RSV bits indicate extensions - RSV1=0x40 for permessage-deflate
    f.rsv1 = (data[0] & 0x40) != 0;
    bool rsv2 = (data[0] & 0x20) != 0;
    bool rsv3 = (data[0] & 0x10) != 0;
    
    if (f.rsv1) {
        std::cout << "[DEBUG] *** RSV1 SET - FRAME IS COMPRESSED (permessage-deflate) ***" << std::endl;
    }
    if (rsv2 || rsv3) {
        std::cout << "[DEBUG] WARNING: RSV2/RSV3 set but not supported!" << std::endl;
    }
    
    f.op = static_cast<opcode>(data[0] & 0x0F);
    
    // Second byte: MASK(1), Payload length(7)
    f.mask = (data[1] & 0x80) != 0;
    uint64_t payload_len = data[1] & 0x7F;
    
    size_t header_size = 2;
    
    // Extended payload length for messages > 125 bytes
    if (payload_len == 126) {
        if (len < 4) return std::nullopt;
        payload_len = (static_cast<uint64_t>(data[2]) << 8) | data[3];
        header_size = 4;
    } else if (payload_len == 127) {
        if (len < 10) return std::nullopt;
        payload_len = 0;
        for (int i = 0; i < 8; ++i) {
            payload_len = (payload_len << 8) | data[2 + i];
        }
        header_size = 10;
    }
    
    // Masking key - required for client→server frames per RFC 6455
    if (f.mask) {
        if (len < header_size + 4) return std::nullopt;
        f.masking_key = (static_cast<uint32_t>(data[header_size]) << 24) |
                        (static_cast<uint32_t>(data[header_size + 1]) << 16) |
                        (static_cast<uint32_t>(data[header_size + 2]) << 8) |
                        data[header_size + 3];
        header_size += 4;
    }
    
    // Check if complete frame is available
    if (len < header_size + payload_len) {
        std::cout << "[DEBUG] parse: NEED MORE DATA - len=" << len
                  << ", header_size=" << header_size
                  << ", payload_len=" << payload_len
                  << ", need=" << (header_size + payload_len) << std::endl;
        return std::nullopt;
    }
    
    std::cout << "[DEBUG] parse: header_size=" << header_size
              << ", payload_len=" << payload_len
              << ", mask=" << f.mask
              << ", total_len=" << len << std::endl;
    
    // Debug: log raw bytes for troubleshooting frame parsing issues
    std::cout << "[DEBUG] parse: Raw bytes at offset 0: ";
    for (size_t i = 0; i < std::min(len, (size_t)20); ++i) {
        printf("%02X ", data[i]);
    }
    std::cout << std::endl;
    
    std::cout << "[DEBUG] parse: Raw bytes at header_size (" << header_size << "): ";
    for (size_t i = header_size; i < std::min(len, header_size + std::min(payload_len, (uint64_t)20)); ++i) {
        printf("%02X ", data[i]);
    }
    std::cout << std::endl;
    
    f.payload_len = payload_len;
    f.payload.assign(data + header_size, data + header_size + payload_len);
    
    // Unmask payload - client frames must be unmasked before processing
    if (f.mask) {
        std::cout << "[DEBUG] parse: Applying mask 0x" << std::hex << f.masking_key << std::dec << std::endl;
        std::cout << "[DEBUG] parse: Payload BEFORE unmask: ";
        for (size_t i = 0; i < std::min(f.payload.size(), (size_t)20); ++i) {
            printf("%02X ", f.payload[i]);
        }
        std::cout << std::endl;
        
        apply_mask(f.payload.data(), f.payload.size(), f.masking_key);
        
        std::cout << "[DEBUG] parse: Payload AFTER unmask: ";
        for (size_t i = 0; i < std::min(f.payload.size(), (size_t)20); ++i) {
            printf("%02X ", f.payload[i]);
        }
        std::cout << std::endl;
    }
    
    // Decompression handled in connection::handle_frame() to maintain persistent zlib context
    
    return f;
}

std::vector<uint8_t> frame_parser::serialize(const frame& f, bool mask, uint32_t mask_key) {
    std::vector<uint8_t> result;
    
    // First byte: FIN bit + opcode
    uint8_t first_byte = (f.fin ? 0x80 : 0x00) | static_cast<uint8_t>(f.op);
    result.push_back(first_byte);
    
    // Second byte + extended length encoding
    if (f.payload_len <= 125) {
        result.push_back(static_cast<uint8_t>((mask ? 0x80 : 0x00) | f.payload_len));
    } else if (f.payload_len <= 65535) {
        result.push_back(static_cast<uint8_t>((mask ? 0x80 : 0x00) | 126));
        result.push_back(static_cast<uint8_t>((f.payload_len >> 8) & 0xFF));
        result.push_back(static_cast<uint8_t>(f.payload_len & 0xFF));
    } else {
        result.push_back(static_cast<uint8_t>((mask ? 0x80 : 0x00) | 127));
        for (int i = 7; i >= 0; --i) {
            result.push_back(static_cast<uint8_t>((f.payload_len >> (i * 8)) & 0xFF));
        }
    }
    
    // Masking key (only for client frames)
    if (mask) {
        result.push_back(static_cast<uint8_t>((mask_key >> 24) & 0xFF));
        result.push_back(static_cast<uint8_t>((mask_key >> 16) & 0xFF));
        result.push_back(static_cast<uint8_t>((mask_key >> 8) & 0xFF));
        result.push_back(static_cast<uint8_t>(mask_key & 0xFF));
    }
    
    // Payload data
    size_t payload_offset = result.size();
    result.insert(result.end(), f.payload.begin(), f.payload.end());
    
    // Apply mask in-place if needed
    if (mask) {
        apply_mask(result.data() + payload_offset, f.payload_len, mask_key);
    }
    
    return result;
}

frame frame_parser::create_text_frame(const std::string& text) {
    frame f;
    f.fin = true;
    f.op = opcode::text;
    f.payload_len = text.size();
    f.payload.assign(text.begin(), text.end());
    return f;
}

frame frame_parser::create_binary_frame(const std::vector<uint8_t>& data) {
    frame f;
    f.fin = true;
    f.op = opcode::binary;
    f.payload_len = data.size();
    f.payload = data;
    return f;
}

frame frame_parser::create_close_frame(uint16_t code, const std::string& reason) {
    frame f;
    f.fin = true;
    f.op = opcode::close;
    
    // Status code in network byte order (big endian) per RFC 6455 section 5.5.1
    f.payload.push_back(static_cast<uint8_t>((code >> 8) & 0xFF));
    f.payload.push_back(static_cast<uint8_t>(code & 0xFF));
    
    f.payload.insert(f.payload.end(), reason.begin(), reason.end());
    f.payload_len = f.payload.size();
    
    return f;
}

frame frame_parser::create_ping_frame() {
    frame f;
    f.fin = true;
    f.op = opcode::ping;
    f.payload_len = 0;
    return f;
}

frame frame_parser::create_pong_frame() {
    frame f;
    f.fin = true;
    f.op = opcode::pong;
    f.payload_len = 0;
    return f;
}

size_t frame_parser::frame_size(uint64_t payload_len, bool masked) {
    size_t base_header;
    if (payload_len <= 125) {
        base_header = 2;
    } else if (payload_len <= 65535) {
        base_header = 4;
    } else {
        base_header = 10;
    }
    
    // Masked frames include 4-byte masking key per RFC 6455
    if (masked) {
        base_header += 4;
    }
    
    return base_header + payload_len;
}

void frame_parser::apply_mask(uint8_t* data, size_t len, uint32_t mask) {
    // XOR masking per RFC 6455 section 5.3
    // Prevents cache poisoning attacks on intermediate proxies
    const uint8_t mask_bytes[4] = {
        static_cast<uint8_t>((mask >> 24) & 0xFF),
        static_cast<uint8_t>((mask >> 16) & 0xFF),
        static_cast<uint8_t>((mask >> 8) & 0xFF),
        static_cast<uint8_t>(mask & 0xFF)
    };
    
    for (size_t i = 0; i < len; ++i) {
        data[i] ^= mask_bytes[i % 4];
    }
}

} // namespace ws
} // namespace streaming