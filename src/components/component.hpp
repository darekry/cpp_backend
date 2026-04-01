#ifndef COMPONENT_HPP
#define COMPONENT_HPP

#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <memory>
#include <variant>

namespace streaming {
namespace components {

// Numeric attribute value for binary protocol (v1.3)
// Allows sending values as native types (int, double, bool) instead of strings
struct numeric_attr {
    enum class type : uint8_t {
        INT32 = 0x02,
        FLOAT64 = 0x03,
        BOOL = 0x04,
        UINT32 = 0x07
    };
    
    type value_type;
    std::variant<int32_t, double, bool, uint32_t> value;
    
    // Constructors for different types
    static numeric_attr from_int32(int32_t v) { return {type::INT32, v}; }
    static numeric_attr from_float64(double v) { return {type::FLOAT64, v}; }
    static numeric_attr from_bool(bool v) { return {type::BOOL, v}; }
    static numeric_attr from_uint32(uint32_t v) { return {type::UINT32, v}; }
};

// UI component representation - mirrors DOM structure for server-driven rendering
struct component {
    std::string id;                              // Unique identifier for DOM manipulation and event routing
    std::string tag;                             // HTML tag name (div, span, button, etc.)
    std::string parent_id;                       // Parent ID establishes DOM hierarchy (empty for root)
    std::vector<std::string> classes;            // CSS classes for styling
    std::string style;                           // Inline styles - used sparingly for dynamic values
    std::string text_content;                    // Text content - mutually exclusive with inner_html
    std::string inner_html;                      // Raw HTML - use cautiously, bypasses sanitization
    std::unordered_map<std::string, std::string> attributes;  // HTML attributes (type, href, etc.)
    std::unordered_map<std::string, numeric_attr> numeric_attributes;  // Numeric attributes for binary protocol (v1.3)
    std::vector<std::string> events;             // Event types to listen for (click, input, etc.)
    uint32_t numeric_id = 0;                     // Numeric ID for fast action routing (v1.4) - 0 = not assigned
    
    component() = default;
    component(std::string_view id, std::string_view tag)
        : id(id), tag(tag) {}
};

} // namespace components
} // namespace streaming

#endif // COMPONENT_HPP