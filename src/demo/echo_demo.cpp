#include "echo_demo.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include <iostream>

namespace streaming {
namespace demo {

std::string echo_demo::name() const {
    return "echo";
}

void echo_demo::init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) {
    // Container - root element attached to 'app'
    ui::elements::div("container")
        .parent("app")
        .class_("container")
        .style("padding: 20px; text-align: center;")
        .send(conn);
    
    // Title - static heading
    ui::elements::h1("title")
        .parent("container")
        .text("Echo Demo")
        .send(conn);
    
    // Description paragraph with styling
    ui::elements::p("desc")
        .parent("container")
        .text("Type something in the input field below:")
        .style("margin: 10px 0; color: #666;")
        .send(conn);
    
    // Input field - demonstrates two-way binding via input events
    ui::elements::input("echo-input")
        .parent("container")
        .class_("input-field")
        .attr("type", "text")
        .attr("placeholder", "Type something...")
        .style("padding: 12px; font-size: 16px; border: 1px solid #ccc; border-radius: 4px; width: 300px; margin: 10px 0;")
        .on("input")
        .send(conn);
    
    // Output div - receives updates on every keystroke
    ui::elements::div("echo-output")
        .parent("container")
        .class_("output")
        .style("margin-top: 20px; padding: 15px; background: #f5f5f5; border-radius: 4px; min-height: 24px;")
        .text("You typed: ")
        .send(conn);
    
    std::cout << "[BINARY] Echo demo UI initialized" << std::endl;
}

void echo_demo::handle_action(
    std::shared_ptr<ws::connection> conn,
    demo_state& state,
    const std::string& component_id,
    const std::string& action,
    const std::string& data
) {
    // Route by component_id
    if (action == "input" && component_id == "echo-input") {
        // For binary protocol, data is already the raw value (parsed from binary on connection level)
        // Or it could be JSON if still using JSON mode - handle both
        std::string value = data;
        
        // Try to extract value from JSON if it looks like JSON
        if (data.find("{") != std::string::npos) {
            size_t pos = data.find("\"value\"");
            if (pos != std::string::npos) {
                size_t start = data.find("\"", pos + 8) + 1;
                size_t end = data.find("\"", start);
                if (start != std::string::npos && end != std::string::npos) {
                    value = data.substr(start, end - start);
                }
            }
        }
        
        state.last_input = value;
        
        // Delta update using fluent API
        ui::update_text(conn, "echo-output", "You typed: " + value);
        
        std::cout << "[BINARY] Echo: " << value << std::endl;
    }
}

} // namespace demo
} // namespace streaming