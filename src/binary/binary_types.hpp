#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <variant>

namespace streaming {

// Binary protocol version (different from app version in config.hpp)
constexpr uint8_t BINARY_PROTOCOL_VERSION = 0x01;

// Frame header size
constexpr size_t FRAME_HEADER_SIZE = 8;

// Message types (msg_type)
enum class MsgType : uint8_t {
    HELLO = 0x01,           // JSON mode
    LOAD_COMPONENT = 0x02,  // Binary
    UPDATE_COMPONENT = 0x03, // Binary
    REMOVE_COMPONENT = 0x04, // Binary
    DATA_UPDATE = 0x05,     // Binary
    EXECUTE_SCRIPT = 0x06,  // Binary
    USER_ACTION = 0x07,     // Binary
    ERROR = 0x08,           // Binary
    LOAD_JS_MODULE = 0x09,  // JSON mode
    LOAD_THEME = 0x0A,      // Binary - theme/CSS variables (v1.2)
    // 0x0B-0x0F Reserved
    BINARY_MODE_READY = 0x10  // Application type - client signals ready for binary
};

// Flags
enum class Flags : uint8_t {
    NONE = 0x00,
    COMPRESSED = 0x01,  // Bit 0
    BATCH = 0x02,       // Bit 1
    ACK_REQ = 0x04,     // Bit 2
    FRAGMENTED = 0x08   // Bit 3
};

// Value types for maps
enum class ValueType : uint8_t {
    NULL_VAL = 0x00,
    STRING = 0x01,
    INT32 = 0x02,
    FLOAT64 = 0x03,
    BOOL = 0x04,
    ARRAY = 0x05,
    MAP = 0x06,
    UINT32 = 0x07,
    COLOR = 0x08,      // CSS color value (v1.2)
    DIMENSION = 0x09   // CSS dimension value (v1.2)
};

// Error codes
enum class ErrorCode : uint16_t {
    INVALID_MESSAGE = 0x01,
    INVALID_TYPE = 0x02,
    INVALID_PAYLOAD = 0x03,
    COMPONENT_NOT_FOUND = 0x04,
    INVALID_COMPONENT = 0x05,
    UNAUTHORIZED = 0x06,
    RATE_LIMITED = 0x07,
    INTERNAL_ERROR = 0x08
};

// Action codes for USER_ACTION
enum class ActionCode : uint8_t {
    CLICK = 0x01,
    INPUT = 0x02,
    CHANGE = 0x03,
    FOCUS = 0x04,
    BLUR = 0x05,
    SUBMIT = 0x06,
    KEYDOWN = 0x07,
    KEYUP = 0x08
};

// Update field codes for UPDATE_COMPONENT
enum class UpdateField : uint8_t {
    TEXT_CONTENT = 0x01,
    INNER_HTML = 0x02,
    STYLE = 0x03,
    CLASSES = 0x04,
    ATTRIBUTES = 0x05,
    DISABLED = 0x06,
    VALUE = 0x07,
    CHECKED = 0x08,
    INDETERMINATE = 0x09,    // For checkbox indeterminate state (v1.2)
    OPTIONS = 0x0A,          // For select options (v1.2)
    SELECTED_INDEX = 0x0B,   // For select selected index (v1.2)
    SELECTED_VALUE = 0x0C,   // For select selected value (v1.2)
    MIN = 0x0D,              // For input[type=range] min (v1.2)
    MAX = 0x0E,              // For input[type=range] max (v1.2)
    STEP = 0x0F              // For input[type=range] step (v1.2)
};

// Frame header structure (8 bytes)
struct FrameHeader {
    uint8_t version;      // 0x01
    uint8_t msg_type;     // MsgType enum
    uint8_t flags;        // Flags enum
    uint8_t reserved;     // 0x00
    uint32_t payload_len; // Big Endian

    FrameHeader() : version(BINARY_PROTOCOL_VERSION), msg_type(0), flags(0), reserved(0), payload_len(0) {}
    FrameHeader(MsgType type, uint32_t len, uint8_t fl = 0) 
        : version(BINARY_PROTOCOL_VERSION), msg_type(static_cast<uint8_t>(type)), 
          flags(fl), reserved(0), payload_len(len) {}
};

// Forward declaration for recursive variant
struct Value;

// Value variant type
struct Value {
    ValueType type;
    std::variant<
        std::monostate,                       // NULL
        std::string,                          // STRING
        int32_t,                              // INT32
        double,                               // FLOAT64
        bool,                                 // BOOL
        std::vector<Value>,                   // ARRAY
        std::map<std::string, Value>,         // MAP
        uint32_t                              // UINT32
    > data;

    Value() : type(ValueType::NULL_VAL), data(std::monostate{}) {}
    Value(std::nullptr_t) : type(ValueType::NULL_VAL), data(std::monostate{}) {}
    Value(const std::string& s) : type(ValueType::STRING), data(s) {}
    Value(std::string&& s) : type(ValueType::STRING), data(std::move(s)) {}
    Value(std::string_view s) : type(ValueType::STRING), data(std::string(s)) {}
    Value(const char* s) : type(ValueType::STRING), data(std::string(s)) {}
    Value(int32_t v) : type(ValueType::INT32), data(v) {}
    Value(uint32_t v) : type(ValueType::UINT32), data(v) {}
    Value(double v) : type(ValueType::FLOAT64), data(v) {}
    Value(bool v) : type(ValueType::BOOL), data(v) {}
    Value(const std::vector<Value>& arr) : type(ValueType::ARRAY), data(arr) {}
    Value(std::vector<Value>&& arr) : type(ValueType::ARRAY), data(std::move(arr)) {}
    Value(const std::map<std::string, Value>& map) : type(ValueType::MAP), data(map) {}
    Value(std::map<std::string, Value>&& map) : type(ValueType::MAP), data(std::move(map)) {}
};

// Helper type for map values
using ValueMap = std::map<std::string, Value>;

} // namespace streaming