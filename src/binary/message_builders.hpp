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
inline std::vector<uint8_t> build_load_component(const components::component& comp) {
    BinaryWriter payload;
    
    // Write component fields
    payload.write_string(comp.id);
    payload.write_string(comp.tag);
    payload.write_string(comp.parent_id);
    payload.write_string_array(comp.classes);
    payload.write_string(comp.text_content);
    payload.write_string(comp.inner_html);
    payload.write_string(comp.style);
    
    // Write attributes as map
    payload.write_uint16(static_cast<uint16_t>(comp.attributes.size()));
    for (const auto& [key, value] : comp.attributes) {
        payload.write_string(key);
        payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));  // STRING type
        payload.write_string(value);
    }
    
    // Write events
    payload.write_string_array(comp.events);
    
    return build_message(MsgType::LOAD_COMPONENT, payload.get_buffer());
}

// Build binary UPDATE_COMPONENT message for text content update
// Uses UpdateField::TEXT_CONTENT per binary-protocol.md section 5.4
inline std::vector<uint8_t> build_update_component_text(const std::string& id, const std::string& text_content) {
    BinaryWriter payload;
    
    // Component ID
    payload.write_string(id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(static_cast<uint8_t>(UpdateField::TEXT_CONTENT));  // TEXT_CONTENT field code
    payload.write_uint8(static_cast<uint8_t>(ValueType::STRING));          // STRING type
    payload.write_string(text_content);
    
    return build_message(MsgType::UPDATE_COMPONENT, payload.get_buffer());
}

// Build binary REMOVE_COMPONENT message
// Per binary-protocol.md section 5.5
inline std::vector<uint8_t> build_remove_component(const std::string& id) {
    BinaryWriter payload;
    payload.write_string(id);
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

} // namespace binary
} // namespace streaming

#endif // BINARY_MESSAGE_BUILDERS_HPP