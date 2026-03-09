#include "binary_writer.hpp"

#ifdef __linux__
#include <endian.h>
#elif defined(__APPLE__)
#include <libkern/OSByteOrder.h>
#define htobe16(x) OSSwapHostToBigInt16(x)
#define htobe32(x) OSSwapHostToBigInt32(x)
#elif defined(_WIN32)
#include <winsock2.h>
#define htobe16(x) htons(x)
#define htobe32(x) htonl(x)
#else
// Fallback - assume little endian
#define htobe16(x) (((x) >> 8) | ((x) << 8))
#define htobe32(x) (((x) >> 24) | (((x) & 0x00FF0000) >> 8) | (((x) & 0x0000FF00) << 8) | ((x) << 24))
#endif

#include <cmath>
#include <limits>

namespace streaming {

BinaryWriter::BinaryWriter(size_t initial_capacity) {
    buffer_.reserve(initial_capacity);
}

void BinaryWriter::ensure_capacity(size_t bytes) {
    if (buffer_.size() + bytes > buffer_.capacity()) {
        buffer_.reserve(std::max(buffer_.capacity() * 2, buffer_.size() + bytes));
    }
}

void BinaryWriter::write_uint8(uint8_t val) {
    buffer_.push_back(val);
}

void BinaryWriter::write_uint16(uint16_t val) {
    ensure_capacity(2);
    buffer_.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));  // High byte first (Big Endian)
    buffer_.push_back(static_cast<uint8_t>(val & 0xFF));          // Low byte second
}

void BinaryWriter::write_uint32(uint32_t val) {
    ensure_capacity(4);
    buffer_.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));  // Byte 3 (MSB)
    buffer_.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));  // Byte 2
    buffer_.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));   // Byte 1
    buffer_.push_back(static_cast<uint8_t>(val & 0xFF));          // Byte 0 (LSB)
}

void BinaryWriter::write_int32(int32_t val) {
    write_uint32(static_cast<uint32_t>(val));
}

void BinaryWriter::write_float64(double val) {
    // IEEE 754 double in Big Endian
    ensure_capacity(8);
    
    // Handle special cases
    if (std::isnan(val)) {
        // Quiet NaN
        buffer_.push_back(0x7F);
        buffer_.push_back(0xF8);
        buffer_.push_back(0x00);
        buffer_.push_back(0x00);
        buffer_.push_back(0x00);
        buffer_.push_back(0x00);
        buffer_.push_back(0x00);
        buffer_.push_back(0x01);
        return;
    }
    
    if (std::isinf(val)) {
        if (val > 0) {
            // +Infinity
            buffer_.push_back(0x7F);
            buffer_.push_back(0xF0);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
        } else {
            // -Infinity
            buffer_.push_back(0xFF);
            buffer_.push_back(0xF0);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
            buffer_.push_back(0x00);
        }
        return;
    }
    
    // Use union for type-punning (standard in C++17)
    union {
        double d;
        uint64_t u;
    } conv;
    conv.d = val;
    
    uint64_t bits = conv.u;
    // Write in Big Endian order
    for (int i = 7; i >= 0; --i) {
        buffer_.push_back(static_cast<uint8_t>((bits >> (i * 8)) & 0xFF));
    }
}

void BinaryWriter::write_string(const std::string& str) {
    write_string(std::string_view(str));
}

void BinaryWriter::write_string(std::string_view str) {
    if (str.size() > std::numeric_limits<uint16_t>::max()) {
        throw BinaryWriteError("String too long for binary protocol (max 65535 bytes)");
    }
    
    write_uint16(static_cast<uint16_t>(str.size()));
    
    if (!str.empty()) {
        ensure_capacity(str.size());
        buffer_.insert(buffer_.end(), str.begin(), str.end());
    }
}

void BinaryWriter::write_string_array(const std::vector<std::string>& arr) {
    if (arr.size() > std::numeric_limits<uint16_t>::max()) {
        throw BinaryWriteError("Array too large for binary protocol (max 65535 elements)");
    }
    
    write_uint16(static_cast<uint16_t>(arr.size()));
    
    for (const auto& str : arr) {
        write_string(str);
    }
}

void BinaryWriter::write_map(const ValueMap& map) {
    if (map.size() > std::numeric_limits<uint16_t>::max()) {
        throw BinaryWriteError("Map too large for binary protocol (max 65535 entries)");
    }
    
    write_uint16(static_cast<uint16_t>(map.size()));
    
    for (const auto& [key, value] : map) {
        write_string(key);
        write_value(value);
    }
}

void BinaryWriter::write_value(const Value& value) {
    write_uint8(static_cast<uint8_t>(value.type));
    
    switch (value.type) {
        case ValueType::NULL_VAL:
            // No data for null
            break;
            
        case ValueType::STRING:
            if (std::holds_alternative<std::string>(value.data)) {
                write_string(std::get<std::string>(value.data));
            }
            break;
            
        case ValueType::INT32:
            if (std::holds_alternative<int32_t>(value.data)) {
                write_int32(std::get<int32_t>(value.data));
            }
            break;
            
        case ValueType::UINT32:
            if (std::holds_alternative<uint32_t>(value.data)) {
                write_uint32(std::get<uint32_t>(value.data));
            }
            break;
            
        case ValueType::FLOAT64:
            if (std::holds_alternative<double>(value.data)) {
                write_float64(std::get<double>(value.data));
            }
            break;
            
        case ValueType::BOOL:
            if (std::holds_alternative<bool>(value.data)) {
                write_uint8(std::get<bool>(value.data) ? 1 : 0);
            }
            break;
            
        case ValueType::ARRAY:
            if (std::holds_alternative<std::vector<Value>>(value.data)) {
                const auto& arr = std::get<std::vector<Value>>(value.data);
                if (arr.size() > std::numeric_limits<uint16_t>::max()) {
                    throw BinaryWriteError("Array too large for binary protocol");
                }
                write_uint16(static_cast<uint16_t>(arr.size()));
                for (const auto& item : arr) {
                    write_value(item);
                }
            }
            break;
            
        case ValueType::MAP:
            if (std::holds_alternative<std::map<std::string, Value>>(value.data)) {
                write_map(std::get<std::map<std::string, Value>>(value.data));
            }
            break;
    }
}

void BinaryWriter::write_header(MsgType type, uint32_t payload_len, uint8_t flags) {
    write_uint8(BINARY_PROTOCOL_VERSION);
    write_uint8(static_cast<uint8_t>(type));
    write_uint8(flags);
    write_uint8(0x00);  // reserved
    write_uint32(payload_len);
}

void BinaryWriter::write_header(const FrameHeader& header) {
    write_uint8(header.version);
    write_uint8(header.msg_type);
    write_uint8(header.flags);
    write_uint8(header.reserved);
    write_uint32(header.payload_len);
}

void BinaryWriter::write_bytes(const uint8_t* data, size_t len) {
    ensure_capacity(len);
    buffer_.insert(buffer_.end(), data, data + len);
}

void BinaryWriter::write_bytes(const char* data, size_t len) {
    write_bytes(reinterpret_cast<const uint8_t*>(data), len);
}

std::vector<uint8_t> BinaryWriter::get_buffer() const {
    return buffer_;
}

const uint8_t* BinaryWriter::data() const {
    return buffer_.data();
}

uint8_t* BinaryWriter::data() {
    return buffer_.data();
}

size_t BinaryWriter::size() const {
    return buffer_.size();
}

bool BinaryWriter::empty() const {
    return buffer_.empty();
}

void BinaryWriter::clear() {
    buffer_.clear();
}

// Static helper methods
uint16_t BinaryWriter::htobe16(uint16_t val) {
    return ::htobe16(val);
}

uint32_t BinaryWriter::htobe32(uint32_t val) {
    return ::htobe32(val);
}

int32_t BinaryWriter::htobe32(int32_t val) {
    return static_cast<int32_t>(::htobe32(static_cast<uint32_t>(val)));
}

} // namespace streaming