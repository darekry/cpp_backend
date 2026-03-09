#include "echo_demo.hpp"
#include "../components/component.hpp"
#include "../binary/message_builders.hpp"
#include <iostream>

namespace streaming {
namespace demo {

std::string echo_demo::name() const {
    return "echo";
}

void echo_demo::init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) {
    // Container attaches to 'app' - the root element defined in bootstrap.html
    components::component container("container", "div");
    container.parent_id = "app";
    container.classes.push_back("container");
    container.style = "padding: 20px; text-align: center;";
    conn->send_binary(binary::build_load_component(container));
    
    // Title component - static content, no event binding needed
    components::component title("title", "h1");
    title.parent_id = "container";
    title.text_content = "Echo Demo";
    conn->send_binary(binary::build_load_component(title));
    
    // Description with styling - demonstrates inline styles for dynamic values
    components::component desc("desc", "p");
    desc.parent_id = "container";
    desc.text_content = "Type something in the input field below:";
    desc.style = "margin: 10px 0; color: #666;";
    conn->send_binary(binary::build_load_component(desc));
    
    // Input field - demonstrates two-way binding via input events
    components::component input("echo-input", "input");
    input.parent_id = "container";
    input.classes.push_back("input-field");
    input.attributes["type"] = "text";
    input.attributes["placeholder"] = "Type something...";
    input.events.push_back("input");  // Register input event
    input.style = "padding: 12px; font-size: 16px; border: 1px solid #ccc; border-radius: 4px; width: 300px; margin: 10px 0;";
    conn->send_binary(binary::build_load_component(input));
    
    // Output div - receives updates on every keystroke for real-time feedback
    components::component output("echo-output", "div");
    output.parent_id = "container";
    output.classes.push_back("output");
    output.style = "margin-top: 20px; padding: 15px; background: #f5f5f5; border-radius: 4px; min-height: 24px;";
    output.text_content = "You typed: ";
    conn->send_binary(binary::build_load_component(output));
    
    std::cout << "[BINARY] Echo demo UI initialized" << std::endl;
}

void echo_demo::handle_action(
    std::shared_ptr<ws::connection> conn,
    demo_state& state,
    const std::string& component_id,
    const std::string& action,
    const std::string& data
) {
    // Route by component_id - allows multiple interactive elements per demo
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
        
        // Delta update - only send changed properties, not full component
        auto msg = binary::build_update_component_text("echo-output", "You typed: " + value);
        conn->send_binary(msg);
        
        std::cout << "[BINARY] Echo: " << value << std::endl;
    }
}

} // namespace demo
} // namespace streaming