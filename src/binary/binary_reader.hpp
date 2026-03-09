#pragma once

#include "binary_types.hpp"

#include <vector>
#include <string>
#include <map>
#include <stdexcept>
#include <cstdint>

namespace streaming {

/**
 * BinaryReader - klasa do deserializacji danych binarnych zgodnie ze specyfikacją protokołu.
 * 
 * Wszystkie wartości multi-byte są odczytywane w Big Endian (Network Byte Order).
 * Rzuca wyjątki przy próbie odczytu poza bufor.
 */
class BinaryReader {
public:
    BinaryReader(const uint8_t* data, size_t size);
    explicit BinaryReader(const std::vector<uint8_t>& data);
    
    // Primitives (Big Endian)
    uint8_t read_uint8();
    uint16_t read_uint16();
    uint32_t read_uint32();
    int32_t read_int32();
    double read_float64();
    
    // String
    std::string read_string();
    
    // Arrays
    std::vector<std::string> read_string_array();
    
    // Map
    ValueMap read_map();
    
    // Value (polymorphic)
    Value read_value();
    
    // Header
    FrameHeader read_header();
    
    // Position
    size_t position() const;
    size_t remaining() const;
    bool at_end() const;
    
    // Seek (optional, for advanced use)
    void seek(size_t offset);
    void skip(size_t bytes);
    
    // Raw access
    const uint8_t* data() const;
    size_t size() const;
    
private:
    const uint8_t* data_;
    size_t size_;
    size_t offset_;
    
    void check_remaining(size_t bytes) const;
    
    // Endianness conversion helpers
    static uint16_t be16toh(uint16_t val);
    static uint32_t be32toh(uint32_t val);
    static int32_t be32toh(int32_t val);
};

// Exception for read errors
class BinaryReadError : public std::runtime_error {
public:
    explicit BinaryReadError(const std::string& msg) 
        : std::runtime_error(msg) {}
};

} // namespace streaming