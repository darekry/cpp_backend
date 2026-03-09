#ifndef BINARY_MESSAGE_BUILDERS_HPP
#define BINARY_MESSAGE_BUILDERS_HPP

#include "../components/component.hpp"
#include "binary_writer.hpp"
#include <string>
#include <vector>

namespace streaming {
namespace binary {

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
        payload.write_uint8(0x01);  // STRING type
        payload.write_string(value);
    }
    
    // Write events
    payload.write_string_array(comp.events);
    
    // Build complete message with header
    BinaryWriter message;
    
    // Header (8 bytes)
    message.write_uint8(0x01);  // version
    message.write_uint8(0x02);  // LOAD_COMPONENT
    message.write_uint8(0x00);  // flags
    message.write_uint8(0x00);  // reserved
    message.write_uint32(static_cast<uint32_t>(payload.size()));
    
    // Append payload
    const auto& payload_data = payload.get_buffer();
    for (uint8_t byte : payload_data) {
        message.write_uint8(byte);
    }
    
    return message.get_buffer();
}

// Build binary UPDATE_COMPONENT message for text content update
// Uses field code 0x01 (TEXT_CONTENT) per binary-protocol.md section 5.4
inline std::vector<uint8_t> build_update_component_text(const std::string& id, const std::string& text_content) {
    BinaryWriter payload;
    
    // Component ID
    payload.write_string(id);
    
    // Updates map (1 entry)
    payload.write_uint16(1);
    payload.write_uint8(0x01);     // TEXT_CONTENT field code (not string!)
    payload.write_uint8(0x01);     // STRING type
    payload.write_string(text_content);
    
    // Build complete message
    BinaryWriter message;
    message.write_uint8(0x01);  // version
    message.write_uint8(0x03);  // UPDATE_COMPONENT
    message.write_uint8(0x00);  // flags
    message.write_uint8(0x00);  // reserved
    message.write_uint32(static_cast<uint32_t>(payload.size()));
    
    const auto& payload_data = payload.get_buffer();
    for (uint8_t byte : payload_data) {
        message.write_uint8(byte);
    }
    
    return message.get_buffer();
}

} // namespace binary
} // namespace streaming

#endif // BINARY_MESSAGE_BUILDERS_HPP