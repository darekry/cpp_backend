#pragma once

#include "binary_types.hpp"

#include <vector>
#include <string>
#include <string_view>
#include <map>
#include <cstring>
#include <stdexcept>

namespace streaming {

/**
 * BinaryWriter - klasa do serializacji danych binarnych zgodnie ze specyfikacją protokołu.
 * 
 * Wszystkie wartości multi-byte są zapisywane w Big Endian (Network Byte Order).
 */
class BinaryWriter {
public:
    explicit BinaryWriter(size_t initial_capacity = 1024);
    
    // Primitives (Big Endian)
    void write_uint8(uint8_t val);
    void write_uint16(uint16_t val);
    void write_uint32(uint32_t val);
    void write_int32(int32_t val);
    void write_float64(double val);
    
    // String (length-prefixed, uint16 + UTF-8)
    void write_string(const std::string& str);
    void write_string(std::string_view str);
    
    // Arrays
    void write_string_array(const std::vector<std::string>& arr);
    
    // Map (key-value)
    void write_map(const ValueMap& map);
    
    // Value (polymorphic)
    void write_value(const Value& value);
    
    // Header
    void write_header(MsgType type, uint32_t payload_len, uint8_t flags = 0);
    void write_header(const FrameHeader& header);
    
    // Raw data
    void write_bytes(const uint8_t* data, size_t len);
    void write_bytes(const char* data, size_t len);
    
    // Result
    std::vector<uint8_t> get_buffer() const;
    const uint8_t* data() const;
    uint8_t* data();
    size_t size() const;
    bool empty() const;
    
    // Clear and reuse
    void clear();
    
private:
    std::vector<uint8_t> buffer_;
    
    void ensure_capacity(size_t bytes);
    
    // Endianness conversion helpers
    static uint16_t htobe16(uint16_t val);
    static uint32_t htobe32(uint32_t val);
    static int32_t htobe32(int32_t val);
};

// Exception for write errors
class BinaryWriteError : public std::runtime_error {
public:
    explicit BinaryWriteError(const std::string& msg) 
        : std::runtime_error(msg) {}
};

} // namespace streaming