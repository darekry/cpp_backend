#ifndef COMPONENT_HPP
#define COMPONENT_HPP

#include <string>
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
    component(const std::string& id, const std::string& tag)
        : id(id), tag(tag) {}
};

// Message builder - constructs JSON protocol messages for WebSocket transport
class message_builder {
public:
    // Session handshake - client uses session_id for reconnection logic
    static std::string hello(const std::string& session_id, const std::string& version = "1.0.0");
    
    // Load new component into DOM - sent for initial UI and when adding elements
    static std::string load_component(const component& comp);
    
    // Update existing component - delta updates reduce bandwidth vs full replacement
    static std::string update_component(const std::string& id, const std::unordered_map<std::string, std::string>& updates);
    
    // Remove component from DOM - cleanup for state transitions
    static std::string remove_component(const std::string& id);
    
    // Push data update - allows server to sync state without full component rebuild
    static std::string data_update(const std::string& key, const std::string& value);
    
    // Error notification - structured errors enable client-side recovery logic
    static std::string error(const std::string& code, const std::string& message);
};

} // namespace components
} // namespace streaming

#endif // COMPONENT_HPP