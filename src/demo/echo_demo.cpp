#include "echo_demo.hpp"
#include "../components/component.hpp"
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
    conn->send(components::message_builder::load_component(container));
    
    // Title component - static content, no event binding needed
    components::component title("title", "h1");
    title.parent_id = "container";
    title.text_content = "Echo Demo";
    conn->send(components::message_builder::load_component(title));
    
    // Description with styling - demonstrates inline styles for dynamic values
    components::component desc("desc", "p");
    desc.parent_id = "container";
    desc.text_content = "Type something in the input field below:";
    desc.style = "margin: 10px 0; color: #666;";
    conn->send(components::message_builder::load_component(desc));
    
    // Input field - demonstrates two-way binding via input events
    components::component input("echo-input", "input");
    input.parent_id = "container";
    input.classes.push_back("input-field");
    input.attributes["type"] = "text";
    input.attributes["placeholder"] = "Type something...";
    input.style = "padding: 12px; font-size: 16px; border: 1px solid #ccc; border-radius: 4px; width: 300px; margin: 10px 0;";
    conn->send(components::message_builder::load_component(input));
    
    // Output div - receives updates on every keystroke for real-time feedback
    components::component output("echo-output", "div");
    output.parent_id = "container";
    output.classes.push_back("output");
    output.style = "margin-top: 20px; padding: 15px; background: #f5f5f5; border-radius: 4px; min-height: 24px;";
    output.text_content = "You typed: ";
    conn->send(components::message_builder::load_component(output));
    
    std::cout << "Echo demo UI initialized" << std::endl;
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
        // Simple JSON extraction - avoids full cJSON overhead for single field
        std::string value;
        size_t pos = data.find("\"value\"");
        if (pos != std::string::npos) {
            size_t start = data.find("\"", pos + 8) + 1;
            size_t end = data.find("\"", start);
            if (start != std::string::npos && end != std::string::npos) {
                value = data.substr(start, end - start);
            }
        }
        
        state.last_input = value;
        
        // Delta update - only send changed properties, not full component
        std::unordered_map<std::string, std::string> updates;
        updates["textContent"] = "You typed: " + value;
        
        auto msg = components::message_builder::update_component("echo-output", updates);
        conn->send(msg);
        
        std::cout << "Echo: " << value << std::endl;
    }
}

} // namespace demo
} // namespace streaming