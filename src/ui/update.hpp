#ifndef UI_UPDATE_HPP
#define UI_UPDATE_HPP

#include "../binary/message_builders.hpp"
#include "../ws/connection.hpp"
#include "../ws/ssl_connection.hpp"
#include <string>
#include <memory>

namespace streaming {
namespace ui {

/**
 * Update - Fluent API for updating existing UI components
 * 
 * This class provides a declarative interface for sending UPDATE_COMPONENT
 * messages to modify existing elements in the DOM.
 * 
 * Example usage:
 *   ui::update("counter-btn")
 *       .text("Count: 42")
 *       .send(conn);
 * 
 * Or using helper function:
 *   ui::update_text(conn, "counter-btn", "Count: 42");
 */
class update {
public:
    // Construct update for component with given ID
    explicit update(const std::string& component_id);
    
    // Update text content
    update& text(const std::string& content);
    
    // Update inline styles
    update& style(const std::string& style_str);
    
    // Update inner HTML
    update& html(const std::string& html_content);
    
    // Send UPDATE_COMPONENT message through connection
    void send(std::shared_ptr<ws::connection> conn) const;

private:
    std::string component_id_;
    std::string text_content_;
    std::string style_;
    std::string inner_html_;
    bool has_text_ = false;
    bool has_style_ = false;
    bool has_html_ = false;
};

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * Quick helper to update just the text content of a component.
 * Most common update operation in demos.
 */
inline void update_text(std::shared_ptr<ws::connection> conn, 
                        const std::string& component_id,
                        const std::string& text) {
    if (!conn) return;
    auto msg = binary::build_update_component_text(component_id, text);
    conn->send_binary(msg);
}

/**
 * Quick helper to update text content over SSL connection.
 */
inline void update_text_ssl(std::shared_ptr<ws::ssl_connection> conn, 
                            const std::string& component_id,
                            const std::string& text) {
    if (!conn) return;
    auto msg = binary::build_update_component_text(component_id, text);
    conn->send_binary(msg);
}

} // namespace ui
} // namespace streaming

#endif // UI_UPDATE_HPP