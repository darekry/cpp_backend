#ifndef COMPONENT_HPP
#define COMPONENT_HPP

#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <memory>

namespace streaming {
namespace components {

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
    std::vector<std::string> events;             // Event types to listen for (click, input, etc.)
    
    component() = default;
    component(std::string_view id, std::string_view tag)
        : id(id), tag(tag) {}
};

} // namespace components
} // namespace streaming

#endif // COMPONENT_HPP