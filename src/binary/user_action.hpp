#ifndef BINARY_USER_ACTION_HPP
#define BINARY_USER_ACTION_HPP

#include "binary_reader.hpp"
#include "binary_writer.hpp"
#include "binary_types.hpp"
#include <string>
#include <vector>
#include <cstdint>

namespace streaming {

// User action data parsed from binary USER_ACTION message
struct UserAction {
    std::string component_id;
    uint32_t numeric_id;        // v1.4: numeric_id for fast routing (0 = not assigned)
    ActionCode action;          // ActionCode jako uint8_t zamiast string
    std::string data_value;     // Extracted "value" from data map for input events
    ValueMap data_map;          // Full data map for advanced parsing (checked, selectedIndex, etc.)
    std::vector<uint8_t> data_binary;  // Serialized binary map for passing through C API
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
    result.numeric_id = 0;  // Default: not assigned
    
    try {
        BinaryReader reader(data, len);
        
        // Skip header (8 bytes)
        reader.read_uint8();  // version
        reader.read_uint8();  // msg_type
        reader.read_uint8();  // flags
        reader.read_uint8();  // reserved
        reader.read_uint32(); // payload_len
        
        // Read payload (v1.4 format)
        result.component_id = reader.read_string();
        result.numeric_id = reader.read_uint32();  // v1.4: numeric_id for fast routing
        result.action = static_cast<ActionCode>(reader.read_uint8());  // ActionCode jako uint8
        
        // Read data map - store full map for advanced parsing
        result.data_map = reader.read_map();
        
        // Serialize map to binary for passing through C API
        {
            BinaryWriter writer(256);
            writer.write_uint16(static_cast<uint16_t>(result.data_map.size()));
            for (const auto& [key, val] : result.data_map) {
                writer.write_string(key);
                writer.write_value(val);
            }
            result.data_binary.assign(writer.data(), writer.data() + writer.size());
        }
        
        // Extract "value" key if present (for backward compatibility)
        if (result.data_map.count("value") > 0) {
            const auto& val = result.data_map["value"];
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

// Helper functions to extract typed values from ValueMap
inline bool get_map_bool(const ValueMap& map, const std::string& key, bool default_val = false) {
    auto it = map.find(key);
    if (it != map.end() && std::holds_alternative<bool>(it->second.data)) {
        return std::get<bool>(it->second.data);
    }
    return default_val;
}

inline int32_t get_map_int32(const ValueMap& map, const std::string& key, int32_t default_val = 0) {
    auto it = map.find(key);
    if (it != map.end()) {
        if (std::holds_alternative<int32_t>(it->second.data)) {
            return std::get<int32_t>(it->second.data);
        } else if (std::holds_alternative<uint32_t>(it->second.data)) {
            return static_cast<int32_t>(std::get<uint32_t>(it->second.data));
        }
    }
    return default_val;
}

inline double get_map_float64(const ValueMap& map, const std::string& key, double default_val = 0.0) {
    auto it = map.find(key);
    if (it != map.end()) {
        if (std::holds_alternative<double>(it->second.data)) {
            return std::get<double>(it->second.data);
        } else if (std::holds_alternative<int32_t>(it->second.data)) {
            return static_cast<double>(std::get<int32_t>(it->second.data));
        } else if (std::holds_alternative<uint32_t>(it->second.data)) {
            return static_cast<double>(std::get<uint32_t>(it->second.data));
        }
    }
    return default_val;
}

inline std::string get_map_string(const ValueMap& map, const std::string& key, const std::string& default_val = "") {
    auto it = map.find(key);
    if (it != map.end() && std::holds_alternative<std::string>(it->second.data)) {
        return std::get<std::string>(it->second.data);
    }
    return default_val;
}

// Parse binary data from C API (const char* data) into ValueMap
// max_size: maximum bytes to read (default 4096, increased from 1024 for larger payloads)
inline ValueMap parse_action_data_binary(const char* data, size_t max_size = 4096) {
    ValueMap result;
    if (!data || !*data) return result;
    
    try {
        // The data is a binary-serialized map
        BinaryReader reader(reinterpret_cast<const uint8_t*>(data), max_size);
        result = reader.read_map();
    } catch (...) {
        // Return empty map on error
    }
    return result;
}

} // namespace streaming

#endif // BINARY_USER_ACTION_HPP