#include "counter_demo.hpp"
#include "../components/component.hpp"
#include <iostream>

namespace streaming {
namespace demo {

std::string counter_demo::name() const {
    return "counter";
}

void counter_demo::init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) {
    // Container attaches to 'app' - the root element defined in bootstrap.html
    components::component container("container", "div");
    container.parent_id = "app";
    container.classes.push_back("container");
    container.style = "padding: 20px; text-align: center;";
    conn->send(components::message_builder::load_component(container));
    
    // Title component - static content, no event binding needed
    components::component title("title", "h1");
    title.parent_id = "container";
    title.text_content = "Counter Demo";
    conn->send(components::message_builder::load_component(title));
    
    // Description with styling - demonstrates inline styles for dynamic values
    components::component desc("desc", "p");
    desc.parent_id = "container";
    desc.text_content = "Click the button to increment the counter!";
    desc.style = "margin: 10px 0; color: #666;";
    conn->send(components::message_builder::load_component(desc));
    
    // Button with state-dependent text - shows server-side state rendering
    components::component btn("counter-btn", "button");
    btn.parent_id = "container";
    btn.classes.push_back("btn");
    btn.text_content = "Count: " + std::to_string(state.counter);
    btn.style = "padding: 12px 24px; font-size: 16px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer;";
    conn->send(components::message_builder::load_component(btn));
    
    std::cout << "Counter demo UI initialized" << std::endl;
}

void counter_demo::handle_action(
    std::shared_ptr<ws::connection> conn,
    demo_state& state,
    const std::string& component_id,
    const std::string& action,
    const std::string& data
) {
    // Route by component_id - allows multiple interactive elements per demo
    if (action == "click" && component_id == "counter-btn") {
        state.counter++;
        
        // Delta update - only send changed properties, not full component
        std::unordered_map<std::string, std::string> updates;
        updates["textContent"] = "Count: " + std::to_string(state.counter);
        
        auto msg = components::message_builder::update_component("counter-btn", updates);
        conn->send(msg);
        
        std::cout << "Counter: " << state.counter << std::endl;
    }
}

} // namespace demo
} // namespace streaming