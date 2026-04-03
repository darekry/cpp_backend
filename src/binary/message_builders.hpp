#ifndef BINARY_MESSAGE_BUILDERS_HPP
#define BINARY_MESSAGE_BUILDERS_HPP

#include "../components/component.hpp"
#include "binary_writer.hpp"
#include "binary_types.hpp"
#include <string>
#include <vector>
#include <functional>

namespace streaming {
namespace binary {

// Helper: Build complete message from payload
// Reduces code duplication across all build_* functions
inline std::vector<uint8_t> build_message(MsgType msg_type, const std::vector<uint8_t>& payload_data) {
    BinaryWriter message;
    message.write_uint8(BINARY_PROTOCOL_VERSION);
    message.write_uint8(static_cast<uint8_t>(msg_type));
    message.write_uint8(static_cast<uint8_t>(Flags::NONE));
    message.write_uint8(0x00);
    message.write_uint32(static_cast<uint32_t>(payload_data.size()));
    
    for (uint8_t byte : payload_data) {
        message.write_uint8(byte);
    }
    
    return message.get_buffer();
}

// Build binary LOAD_COMPONENT message from component struct
// Used by all demos to serialize components for binary protocol
// v1.4: Supports numeric_id for fast action routing
// v1.3: Supports numeric_attributes for native type transmission
inline std::vector<uint8_t> build_load_component(const components::component& comp) {
    BinaryWriter payload;
    
    // Write component fields
    payload.write_string(comp.id);
    payload.write_uint32(comp.numeric_id);  // v1.4: numeric_id for fast routing
    payload.write_string(comp.tag);
    payload.write_string(comp.parent_id);
    payload.write_string_array(comp.classes);
    payload.write_string(comp.text_content);
    payload.write_string(comp.inner_html);
    payload.write_string(comp.style);
    
    // Write attributes as map (string attributes + numeric attributes)
    // Total count = string attributes + numeric attributes
    uint16_t total_attrs = static_cast<uint16_t>(comp.attributes.size() + comp.numeric_attributes.size());
    payload.write_uint16(total_attrs);
    
    // Write string attributes
    for (const auto& [key, value] : comp.attributes) {
        payload.write_string(key);
        payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));  // STRING type
        payload.write_string(value);
    }
    
    // Write numeric attributes (v1.3) - native types, no string conversion
    for (const auto& [key, num_attr] : comp.numeric_attributes) {
        payload.write_string(key);
        payload.write_uint8(static_cast<uint8_t>(num_attr.value_type));
        
        // Write value based on type
        switch (num_attr.value_type) {
            case components::numeric_attr::type::INT32:
                payload.write_int32(std::get<int32_t>(num_attr.value));
                break;
            case components::numeric_attr::type::FLOAT64:
                payload.write_float64(std::get<double>(num_attr.value));
                break;
            case components::numeric_attr::type::BOOL:
                payload.write_uint8(std::get<bool>(num_attr.value) ? 1 : 0);
                break;
            case components::numeric_attr::type::UINT32:
                payload.write_uint32(std::get<uint32_t>(num_attr.value));
                break;
        }
    }
    
    // Write events
    payload.write_string_array(comp.events);
    
    return build_message(MsgType::LOAD_COMPONENT, payload.get_buffer());
}

// Build binary UPDATE_COMPONENT message for text content update
// Uses UpdateField::TEXT_CONTENT per binary-protocol.md section 5.4
// v1.5: Uses numeric_id instead of string id
inline std::vector<uint8_t> build_update_component_text(uint32_t numeric_id, const std::string& text_content) {
    BinaryWriter payload;
    
    // Component numeric_id (v1.5)
    payload.write_uint32(numeric_id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::TEXT_CONTENT));  // TEXT_CONTENT field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));          // STRING type
    payload.write_string(text_content);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

// Build binary REMOVE_COMPONENT message
// Per binary-protocol.md section 5.5
// v1.5: Uses numeric_id instead of string id
inline std::vector<uint8_t> build_remove_component(uint32_t numeric_id) {
    BinaryWriter payload;
    payload.write_uint32(numeric_id);
    return build_message(MsgType::REMOVE_COMPONENT, payload.get_buffer());
}

// Build binary EXECUTE_SCRIPT message
// Per binary-protocol.md: msg_type 0x06, payload = script (string)
inline std::vector<uint8_t> build_execute_script(const std::string& script) {
    BinaryWriter payload;
    payload.write_string(script);
    return build_message(MsgType::EXECUTE_SCRIPT, payload.get_buffer());
}

// Build binary DATA_UPDATE message for int32 value
// Per binary-protocol.md: msg_type 0x05, payload = data_id (uint16) + value_type (uint8) + value
inline std::vector<uint8_t> build_data_update_int32(uint16_t data_id, int32_t value) {
    BinaryWriter payload;
    payload.write_uint16(data_id);
    payload.write_uint8(static_cast<uint8_t>(ValueType::INT32));
    payload.write_int32(value);
    return build_message(MsgType::DATA_UPDATE, payload.get_buffer());
}

// Build binary DATA_UPDATE message for uint32 value
inline std::vector<uint8_t> build_data_update_uint32(uint16_t data_id, uint32_t value) {
    BinaryWriter payload;
    payload.write_uint16(data_id);
    payload.write_uint8(static_cast<uint8_t>(ValueType::UINT32));
    payload.write_uint32(value);
    return build_message(MsgType::DATA_UPDATE, payload.get_buffer());
}

// Build binary DATA_UPDATE message for float64 value
inline std::vector<uint8_t> build_data_update_float64(uint16_t data_id, double value) {
    BinaryWriter payload;
    payload.write_uint16(data_id);
    payload.write_uint8(static_cast<uint8_t>(ValueType::FLOAT64));
    payload.write_float64(value);
    return build_message(MsgType::DATA_UPDATE, payload.get_buffer());
}

// Build binary LOAD_THEME message for CSS variables (v1.2)
// Per spec: msg_type 0x0A, payload = theme_id (string) + css_vars (map)
inline std::vector<uint8_t> build_load_theme(
    const std::string& theme_id,
    const std::vector<std::pair<std::string, std::string>>& css_vars) {
    BinaryWriter payload;
    
    // Theme ID
    payload.write_string(theme_id);
    
    // CSS variables as map
    payload.write_uint16(static_cast<uint16_t>(css_vars.size()));
    for (const auto& [key, value] : css_vars) {
        payload.write_string(key);
        payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));
        payload.write_string(value);
    }
    
    return build_message(MsgType::LOAD_THEME, payload.get_buffer());
}

// ============================================================================
// v1.5 Update Component Builders (uses numeric_id)
// ============================================================================

// Build binary UPDATE_COMPONENT message for checked state (v1.5)
// Uses UpdateField::CHECKED (0x08)
inline std::vector<uint8_t> build_update_component_checked(uint32_t numeric_id, bool checked) {
    BinaryWriter payload;
    
    // Component numeric_id (v1.5)
    payload.write_uint32(numeric_id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::CHECKED));  // CHECKED field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::BOOL));       // BOOL type
    payload.write_uint8(checked ? 1 : 0);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

// Build binary UPDATE_COMPONENT message for min value (v1.5)
// Uses UpdateField::MIN (0x0D)
inline std::vector<uint8_t> build_update_component_min(uint32_t numeric_id, double min) {
    BinaryWriter payload;
    
    // Component numeric_id (v1.5)
    payload.write_uint32(numeric_id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::MIN));       // MIN field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::FLOAT64));     // FLOAT64 type
    payload.write_float64(min);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

// Build binary UPDATE_COMPONENT message for max value (v1.5)
// Uses UpdateField::MAX (0x0E)
inline std::vector<uint8_t> build_update_component_max(uint32_t numeric_id, double max) {
    BinaryWriter payload;
    
    // Component numeric_id (v1.5)
    payload.write_uint32(numeric_id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::MAX));       // MAX field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::FLOAT64));     // FLOAT64 type
    payload.write_float64(max);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

// Build binary UPDATE_COMPONENT message for value (double) (v1.5)
// Uses UpdateField::VALUE (0x07)
inline std::vector<uint8_t> build_update_component_value_double(uint32_t numeric_id, double value) {
    BinaryWriter payload;
    
    // Component numeric_id (v1.5)
    payload.write_uint32(numeric_id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::VALUE));     // VALUE field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::FLOAT64));     // FLOAT64 type
    payload.write_float64(value);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

// Build binary UPDATE_COMPONENT message for value (string) (v1.5)
// Uses UpdateField::VALUE (0x07) - for input elements
inline std::vector<uint8_t> build_update_component_value_string(uint32_t numeric_id, const std::string& value) {
    BinaryWriter payload;
    
    // Component numeric_id (v1.5)
    payload.write_uint32(numeric_id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::VALUE));     // VALUE field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));      // STRING type
    payload.write_string(value);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

} // namespace binary
} // namespace streaming

#endif // BINARY_MESSAGE_BUILDERS_HPP