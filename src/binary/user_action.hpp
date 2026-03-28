#ifndef BINARY_USER_ACTION_HPP
#define BINARY_USER_ACTION_HPP

#include "binary_reader.hpp"
#include "binary_types.hpp"
#include <string>
#include <vector>
#include <cstdint>

namespace streaming {

// User action data parsed from binary USER_ACTION message
struct UserAction {
    std::string component_id;
    ActionCode action;          // ActionCode jako uint8_t zamiast string
    std::string data_value;     // Extracted "value" from data map for input events
};

// Helper function to convert ActionCode to string (tylko do debugowania)
inline const char* action_code_to_string(ActionCode code) {
    switch (code) {
        case ActionCode::CLICK:  return "click";
        case ActionCode::INPUT:  return "input";
        case ActionCode::CHANGE: return "change";
        case ActionCode::FOCUS:  return "focus";
        case ActionCode::BLUR:   return "blur";
        case ActionCode::SUBMIT: return "submit";
        case ActionCode::KEYDOWN: return "keydown";
        case ActionCode::KEYUP:   return "keyup";
        default: return "unknown";
    }
}

// Parse binary USER_ACTION message
inline UserAction parse_binary_user_action(const uint8_t* data, size_t len) {
    UserAction result;
    
    try {
        BinaryReader reader(data, len);
        
        // Skip header (8 bytes)
        reader.read_uint8();  // version
        reader.read_uint8();  // msg_type
        reader.read_uint8();  // flags
        reader.read_uint8();  // reserved
        reader.read_uint32(); // payload_len
        
        // Read payload
        result.component_id = reader.read_string();
        result.action = static_cast<ActionCode>(reader.read_uint8());  // ActionCode jako uint8
        
        // Read data map and extract "value" key if present
        auto data_map = reader.read_map();
        if (data_map.count("value") > 0) {
            // Get the value - it's stored as a variant in .data field
            const auto& val = data_map["value"];
            if (std::holds_alternative<std::string>(val.data)) {
                result.data_value = std::get<std::string>(val.data);
            } else if (std::holds_alternative<int32_t>(val.data)) {
                result.data_value = std::to_string(std::get<int32_t>(val.data));
            } else if (std::holds_alternative<uint32_t>(val.data)) {
                result.data_value = std::to_string(std::get<uint32_t>(val.data));
            } else if (std::holds_alternative<double>(val.data)) {
                result.data_value = std::to_string(std::get<double>(val.data));
            } else if (std::holds_alternative<bool>(val.data)) {
                result.data_value = std::get<bool>(val.data) ? "true" : "false";
            }
        }
    } catch (const std::exception& e) {
        // Return empty result on error
    }
    
    return result;
}

} // namespace streaming

#endif // BINARY_USER_ACTION_HPP