#include "element.hpp"
#include <iostream>

namespace streaming {
namespace ui {

// ============================================================================
// Element Implementation
// ============================================================================

element::element(const std::string& id, const std::string& tag)
    : comp_(id, tag) {
}

element& element::parent(const std::string& parent_id) {
    comp_.parent_id = parent_id;
    return *this;
}

element& element::class_(const std::string& class_name) {
    comp_.classes.push_back(class_name);
    return *this;
}

element& element::classes(std::initializer_list<std::string> class_list) {
    for (const auto& cls : class_list) {
        comp_.classes.push_back(cls);
    }
    return *this;
}

element& element::text(const std::string& content) {
    comp_.text_content = content;
    return *this;
}

element& element::style(const std::string& style_str) {
    comp_.style = style_str;
    return *this;
}

element& element::html(const std::string& html_content) {
    comp_.inner_html = html_content;
    return *this;
}

element& element::attr(const std::string& key, const std::string& value) {
    comp_.attributes[key] = value;
    return *this;
}

element& element::on(const std::string& event_type) {
    comp_.events.push_back(event_type);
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

} // namespace ui
} // namespace streaming