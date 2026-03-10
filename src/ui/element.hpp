#ifndef UI_ELEMENT_HPP
#define UI_ELEMENT_HPP

#include "../components/component.hpp"
#include "../binary/message_builders.hpp"
#include "../ws/connection.hpp"
#include <string>
#include <vector>
#include <memory>

namespace streaming {
namespace ui {

/**
 * Element - Fluent API for building UI components
 * 
 * This class provides a declarative, chainable interface for creating
 * and sending UI components over WebSocket. It abstracts away the
 * binary protocol details and component struct manipulation.
 * 
 * Example usage:
 *   ui::element("btn", "button")
 *       .parent("container")
 *       .class_("btn")
 *       .text("Click me")
 *       .on("click")
 *       .send(conn);
 */
class element {
public:
    // Construct element with id and HTML tag
    element(const std::string& id, const std::string& tag);
    
    // Set parent element ID (establishes DOM hierarchy)
    element& parent(const std::string& parent_id);
    
    // Add single CSS class
    element& class_(const std::string& class_name);
    
    // Add multiple CSS classes
    element& classes(std::initializer_list<std::string> class_list);
    
    // Set text content (mutually exclusive with inner_html)
    element& text(const std::string& content);
    
    // Set inline styles
    element& style(const std::string& style_str);
    
    // Set inner HTML (use cautiously, bypasses sanitization)
    element& html(const std::string& html_content);
    
    // Set HTML attribute (type, href, disabled, etc.)
    element& attr(const std::string& key, const std::string& value);
    
    // Register event listener (click, input, change, etc.)
    element& on(const std::string& event_type);
    
    // Build and send LOAD_COMPONENT message through connection
    void send(std::shared_ptr<ws::connection> conn) const;
    
    // Get underlying component (for advanced use)
    const components::component& get_component() const { return comp_; }
    
private:
    components::component comp_;
};

// ============================================================================
// Element Factory Functions
// ============================================================================

namespace elements {

// Create div element
inline element div(const std::string& id) {
    return element(id, "div");
}

// Create span element
inline element span(const std::string& id) {
    return element(id, "span");
}

// Create button element
inline element button(const std::string& id) {
    return element(id, "button");
}

// Create heading element (h1-h6)
inline element h1(const std::string& id) {
    return element(id, "h1");
}

inline element h2(const std::string& id) {
    return element(id, "h2");
}

inline element h3(const std::string& id) {
    return element(id, "h3");
}

// Create paragraph element
inline element p(const std::string& id) {
    return element(id, "p");
}

// Create input element
inline element input(const std::string& id) {
    return element(id, "input");
}

// Create form element
inline element form(const std::string& id) {
    return element(id, "form");
}

// Create anchor element
inline element a(const std::string& id) {
    return element(id, "a");
}

// Create unordered list
inline element ul(const std::string& id) {
    return element(id, "ul");
}

// Create list item
inline element li(const std::string& id) {
    return element(id, "li");
}

} // namespace elements

} // namespace ui
} // namespace streaming

#endif // UI_ELEMENT_HPP