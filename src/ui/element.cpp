#include "element.hpp"
#include <iostream>
#include <sstream>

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

element& element::options(std::vector<option_item> opts) {
    options_ = std::move(opts);
    has_options_ = true;
    return *this;
}

element& element::min(double value) {
    min_value_ = value;
    has_min_ = true;
    return *this;
}

element& element::max(double value) {
    max_value_ = value;
    has_max_ = true;
    return *this;
}

element& element::step(double value) {
    step_value_ = value;
    has_step_ = true;
    return *this;
}

element& element::checked(bool value) {
    checked_value_ = value;
    has_checked_ = true;
    return *this;
}

element& element::value(double val) {
    value_ = val;
    has_value_ = true;
    return *this;
}

element& element::numeric_id(uint32_t id) {
    comp_.numeric_id = id;
    return *this;
}

element& element::data_id(uint16_t id) {
    comp_.numeric_attributes["data-id"] =
        components::numeric_attr::from_uint32(id);
    return *this;
}

// Helper method to build component with v1.2 attributes
components::component element::build_send_component() const {
    components::component send_comp = comp_;
    
    if (has_min_) {
        std::ostringstream oss;
        oss << min_value_;
        send_comp.attributes["min"] = oss.str();
    }
    if (has_max_) {
        std::ostringstream oss;
        oss << max_value_;
        send_comp.attributes["max"] = oss.str();
    }
    if (has_step_) {
        std::ostringstream oss;
        oss << step_value_;
        send_comp.attributes["step"] = oss.str();
    }
    if (has_checked_) {
        if (checked_value_) {
            send_comp.attributes["checked"] = "";
        } else {
            send_comp.attributes.erase("checked");
        }
    }
    
    // v1.3: Native numeric value - no string conversion
    // Sends as FLOAT64 in binary protocol
    if (has_value_) {
        send_comp.numeric_attributes["value"] = 
            components::numeric_attr::from_float64(value_);
    }
    
    return send_comp;
}

void element::send(std::shared_ptr<ws::connection> conn) const {
    if (!conn) {
        std::cerr << "[UI] Error: null connection in element::send()" << std::endl;
        return;
    }
    
    components::component send_comp = build_send_component();
    auto msg = binary::build_load_component(send_comp);
    conn->send_binary(msg);
}

void element::send_ssl(std::shared_ptr<ws::ssl_connection> conn) const {
    if (!conn) {
        std::cerr << "[UI] Error: null ssl_connection in element::send_ssl()" << std::endl;
        return;
    }
    
    components::component send_comp = build_send_component();
    auto msg = binary::build_load_component(send_comp);
    conn->send_binary(msg);
}

} // namespace ui
} // namespace streaming