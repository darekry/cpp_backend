#ifndef UI_ELEMENT_HPP
#define UI_ELEMENT_HPP

#include "../components/component.hpp"
#include "../binary/message_builders.hpp"
#include "../ws/connection.hpp"
#include "../ws/ssl_connection.hpp"
#include <string>
#include <string_view>
#include <vector>
#include <memory>

namespace streaming {
namespace ui {

/**
 * option_item - Structure for select element options (v1.2)
 */
struct option_item {
    std::string value;
    std::string text;
    bool selected = false;
    bool disabled = false;
    
    option_item() = default;
    option_item(std::string v, std::string t, bool sel = false, bool dis = false)
        : value(std::move(v)), text(std::move(t)), selected(sel), disabled(dis) {}
};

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
    element(std::string_view id, std::string_view tag);
    
    // Set parent element ID (establishes DOM hierarchy)
    element& parent(std::string_view parent_id);
    
    // Add single CSS class
    element& class_(std::string_view class_name);
    
    // Add multiple CSS classes
    element& classes(std::initializer_list<std::string> class_list);
    
    // Set text content (mutually exclusive with inner_html)
    element& text(std::string_view content);
    
    // Set inline styles
    element& style(std::string_view style_str);
    
    // Set inner HTML (use cautiously, bypasses sanitization)
    element& html(std::string_view html_content);
    
    // Set HTML attribute (type, href, disabled, etc.)
    element& attr(std::string_view key, std::string_view value);
    
    // Register event listener (click, input, change, etc.)
    element& on(std::string_view event_type);
    
    // Set options for select element (v1.2)
    element& options(std::vector<option_item> opts);
    
    // Set min value for input[type=range] (v1.2)
    element& min(double value);
    
    // Set max value for input[type=range] (v1.2)
    element& max(double value);
    
    // Set step value for input[type=range] (v1.2)
    element& step(double value);
    
    // Set checked state for checkbox (v1.2)
    element& checked(bool value);
    
    // Set value for input/progress elements (v1.2)
    // Sends as FLOAT64 in binary protocol - no string conversion
    element& value(double val);
    
    // Set numeric ID for fast action routing (v1.4)
    // When set, USER_ACTION includes this ID for O(1) routing in app_handle_action()
    element& numeric_id(uint32_t id);
    
    // Set data-id attribute for binary data binding
    // Binds element to a specific data_id for DATA_UPDATE messages
    element& data_id(uint16_t id);
    
    // Build and send LOAD_COMPONENT message through connection
    void send(std::shared_ptr<ws::connection> conn) const;
    
    // Build and send LOAD_COMPONENT message through SSL connection
    void send_ssl(std::shared_ptr<ws::ssl_connection> conn) const;
    
    // Get underlying component (for advanced use)
    const components::component& get_component() const noexcept { return comp_; }

private:
    components::component comp_;
    std::vector<option_item> options_;
    double min_value_ = 0.0;
    double max_value_ = 0.0;
    double step_value_ = 0.0;
    double value_ = 0.0;
    bool has_options_ = false;
    bool has_min_ = false;
    bool has_max_ = false;
    bool has_step_ = false;
    bool has_value_ = false;
    bool checked_value_ = false;
    bool has_checked_ = false;
    
    // Helper method to build component with v1.2 attributes (min/max/step/checked)
    // Used by both send() and send_ssl() to avoid code duplication
    components::component build_send_component() const;
};

// ============================================================================
// Element Factory Functions
// ============================================================================

namespace elements {

// Create div element
inline element div(std::string_view id) {
    return element(id, "div");
}

// Create span element
inline element span(std::string_view id) {
    return element(id, "span");
}

// Create button element
inline element button(std::string_view id) {
    return element(id, "button");
}

// Create heading element (h1-h6)
inline element h1(std::string_view id) {
    return element(id, "h1");
}

inline element h2(std::string_view id) {
    return element(id, "h2");
}

inline element h3(std::string_view id) {
    return element(id, "h3");
}

// Create paragraph element
inline element p(std::string_view id) {
    return element(id, "p");
}

// Create input element
inline element input(std::string_view id) {
    return element(id, "input");
}

// Create form element
inline element form(std::string_view id) {
    return element(id, "form");
}

// Create anchor element
inline element a(std::string_view id) {
    return element(id, "a");
}

// Create unordered list
inline element ul(std::string_view id) {
    return element(id, "ul");
}

// Create list item
inline element li(std::string_view id) {
    return element(id, "li");
}

} // namespace elements

} // namespace ui
} // namespace streaming

#endif // UI_ELEMENT_HPP