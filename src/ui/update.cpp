#include "update.hpp"
#include <iostream>

namespace streaming {
namespace ui {

// ============================================================================
// Update Implementation (v1.5 - uses numeric_id)
// ============================================================================

update::update(uint32_t numeric_id)
    : numeric_id_(numeric_id) {
}

update& update::text(const std::string& content) {
    text_content_ = content;
    has_text_ = true;
    return *this;
}

update& update::style(const std::string& style_str) {
    style_ = style_str;
    has_style_ = true;
    return *this;
}

update& update::html(const std::string& html_content) {
    inner_html_ = html_content;
    has_html_ = true;
    return *this;
}

void update::send(std::shared_ptr<ws::connection> conn) const {
    if (!conn) {
        std::cerr << "[UI] Error: null connection in update::send()" << std::endl;
        return;
    }
    
    // Use the simple text update if only text is set
    if (has_text_ && !has_style_ && !has_html_) {
        auto msg = binary::build_update_component_text(numeric_id_, text_content_);
        conn->send_binary(msg);
        return;
    }
    
    // For multiple updates, we need to build a more complex message
    // For now, just support text updates as that's what demos need
    if (has_text_) {
        auto msg = binary::build_update_component_text(numeric_id_, text_content_);
        conn->send_binary(msg);
    }
    
    // TODO: Add support for style and html updates when needed
    // This would require extending message_builders.hpp with a more general
    // build_update_component() function that takes a map of updates
}

} // namespace ui
} // namespace streaming