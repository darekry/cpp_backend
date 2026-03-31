#include "element.hpp"
#include <iostream>

namespace streaming {
namespace ui {

// ============================================================================
// Element Implementation
// ============================================================================

element::element(std::string_view id, std::string_view tag)
    : comp_(id, tag) {
}

element& element::parent(std::string_view parent_id) {
    comp_.parent_id = parent_id;
    return *this;
}

element& element::class_(std::string_view class_name) {
    comp_.classes.push_back(std::string(class_name));
    return *this;
}

element& element::classes(std::initializer_list<std::string> class_list) {
    for (const auto& cls : class_list) {
        comp_.classes.push_back(cls);
    }
    return *this;
}

element& element::text(std::string_view content) {
    comp_.text_content = content;
    return *this;
}

element& element::style(std::string_view style_str) {
    comp_.style = style_str;
    return *this;
}

element& element::html(std::string_view html_content) {
    comp_.inner_html = html_content;
    return *this;
}

element& element::attr(std::string_view key, std::string_view value) {
    comp_.attributes[std::string(key)] = value;
    return *this;
}

element& element::on(std::string_view event_type) {
    comp_.events.push_back(std::string(event_type));
    return *this;
}

void element::send(std::shared_ptr<ws::connection> conn) const {
    if (!conn) {
        std::cerr << "[UI] Error: null connection in element::send()" << std::endl;
        return;
    }
    
    auto msg = binary::build_load_component(comp_);
    conn->send_binary(msg);
}

void element::send_ssl(std::shared_ptr<ws::ssl_connection> conn) const {
    if (!conn) {
        std::cerr << "[UI] Error: null ssl_connection in element::send_ssl()" << std::endl;
        return;
    }
    
    auto msg = binary::build_load_component(comp_);
    conn->send_binary(msg);
}

} // namespace ui
} // namespace streaming