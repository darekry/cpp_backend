#include "binary_reader.hpp"

#ifdef __linux__
#include <endian.h>
#elif defined(__APPLE__)
#include <libkern/OSByteOrder.h>
#define be16toh(x) OSSwapBigToHostInt16(x)
#define be32toh(x) OSSwapBigToHostInt32(x)
#elif defined(_WIN32)
#include <winsock2.h>
#define be16toh(x) ntohs(x)
#define be32toh(x) ntohl(x)
#else
// Fallback - assume little endian
#define be16toh(x) (((x) >> 8) | ((x) << 8))
#define be32toh(x) (((x) >> 24) | (((x) & 0x00FF0000) >> 8) | (((x) & 0x0000FF00) << 8) | ((x) << 24))
#endif

#include <cstring>

namespace streaming {

BinaryReader::BinaryReader(const uint8_t* data, size_t size)
    : data_(data), size_(size), offset_(0) {
}

BinaryReader::BinaryReader(const std::vector<uint8_t>& data)
    : data_(data.data()), size_(data.size()), offset_(0) {
}

void BinaryReader::check_remaining(size_t bytes) const {
    if (offset_ + bytes > size_) {
        throw BinaryReadError("Attempt to read beyond buffer: offset=" + 
            std::to_string(offset_) + ", requested=" + std::to_string(bytes) + 
            ", size=" + std::to_string(size_));
    }
}

uint8_t BinaryReader::read_uint8() {
    check_remaining(1);
    return data_[offset_++];
}

uint16_t BinaryReader::read_uint16() {
    check_remaining(2);
    // Manual Big Endian construction - no need for be16toh()
    // The shift operations already produce the correct value
    uint16_t val = (static_cast<uint16_t>(data_[offset_]) << 8) |
                   static_cast<uint16_t>(data_[offset_ + 1]);
    offset_ += 2;
    return val;
}

uint32_t BinaryReader::read_uint32() {
    check_remaining(4);
    // Manual Big Endian construction - no need for be32toh()
    // The shift operations already produce the correct value
    uint32_t val = (static_cast<uint32_t>(data_[offset_]) << 24) |
                   (static_cast<uint32_t>(data_[offset_ + 1]) << 16) |
                   (static_cast<uint32_t>(data_[offset_ + 2]) << 8) |
                   static_cast<uint32_t>(data_[offset_ + 3]);
    offset_ += 4;
    return val;
}

int32_t BinaryReader::read_int32() {
    return static_cast<int32_t>(read_uint32());
}

double BinaryReader::read_float64() {
    check_remaining(8);
    
    // Read 8 bytes in Big Endian order
    uint64_t bits = 
        (static_cast<uint64_t>(data_[offset_]) << 56) |
        (static_cast<uint64_t>(data_[offset_ + 1]) << 48) |
        (static_cast<uint64_t>(data_[offset_ + 2]) << 40) |
        (static_cast<uint64_t>(data_[offset_ + 3]) << 32) |
        (static_cast<uint64_t>(data_[offset_ + 4]) << 24) |
        (static_cast<uint64_t>(data_[offset_ + 5]) << 16) |
        (static_cast<uint64_t>(data_[offset_ + 6]) << 8) |
        static_cast<uint64_t>(data_[offset_ + 7]);
    
    offset_ += 8;
    
    // Use union for type-punning (standard in C++17)
    union {
        double d;
        uint64_t u;
    } conv;
    conv.u = bits;
    
    return conv.d;
}

std::string BinaryReader::read_string() {
    uint16_t len = read_uint16();
    
    if (len == 0) {
        return "";
    }
    
    check_remaining(len);
    
    std::string result(reinterpret_cast<const char*>(data_ + offset_), len);
    offset_ += len;
    
    return result;
}

std::vector<std::string> BinaryReader::read_string_array() {
    uint16_t count = read_uint16();
    
    std::vector<std::string> arr;
    arr.reserve(count);
    
    for (uint16_t i = 0; i < count; ++i) {
        arr.push_back(read_string());
    }
    
    return arr;
}

ValueMap BinaryReader::read_map() {
    uint16_t count = read_uint16();
    
    ValueMap map;
    
    for (uint16_t i = 0; i < count; ++i) {
        std::string key = read_string();
        Value value = read_value();
        map[key] = std::move(value);
    }
    
    return map;
}

Value BinaryReader::read_value() {
    uint8_t type_byte = read_uint8();
    ValueType type = static_cast<ValueType>(type_byte);
    
    switch (type) {
        case ValueType::NULL_VAL:
            return Value(nullptr);
            
        case ValueType::STRING:
            return Value(read_string());
            
        case ValueType::INT32:
            return Value(read_int32());
            
        case ValueType::UINT32:
            return Value(read_uint32());
            
        case ValueType::FLOAT64:
            return Value(read_float64());
            
        case ValueType::BOOL:
            return Value(read_uint8() != 0);
            
        case ValueType::ARRAY: {
            uint16_t count = read_uint16();
            std::vector<Value> arr;
            arr.reserve(count);
            for (uint16_t i = 0; i < count; ++i) {
                arr.push_back(read_value());
            }
            return Value(arr);
        }
        
        case ValueType::MAP:
            return Value(read_map());
            
        default:
            throw BinaryReadError("Unknown value type: " + std::to_string(type_byte));
    }
}

FrameHeader BinaryReader::read_header() {
    FrameHeader header;
    header.version = read_uint8();
    header.msg_type = read_uint8();
    header.flags = read_uint8();
    header.reserved = read_uint8();
    header.payload_len = read_uint32();
    return header;
}

size_t BinaryReader::position() const {
    return offset_;
}

size_t BinaryReader::remaining() const {
    return size_ - offset_;
}

bool BinaryReader::at_end() const {
    return offset_ >= size_;
}

void BinaryReader::seek(size_t offset) {
    if (offset > size_) {
        throw BinaryReadError("Seek beyond buffer: offset=" + 
            std::to_string(offset) + ", size=" + std::to_string(size_));
    }
    offset_ = offset;
}

void BinaryReader::skip(size_t bytes) {
    check_remaining(bytes);
    offset_ += bytes;
}

const uint8_t* BinaryReader::data() const {
    return data_;
}

size_t BinaryReader::size() const {
    return size_;
}

// Static helper methods
uint16_t BinaryReader::be16toh(uint16_t val) {
    return ::be16toh(val);
}

uint32_t BinaryReader::be32toh(uint32_t val) {
    return ::be32toh(val);
}

int32_t BinaryReader::be32toh(int32_t val) {
    return static_cast<int32_t>(::be32toh(static_cast<uint32_t>(val)));
}

} // namespace streaming