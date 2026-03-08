#include "counter_demo.hpp"
#include "../components/component.hpp"
#include <iostream>

namespace streaming {
namespace demo {

std::string counter_demo::name() const {
    return "counter";
}

void counter_demo::init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) {
    // Create container div
    components::component container("container", "div");
    container.parent_id = "app";
    container.classes.push_back("container");
    container.style = "padding: 20px; text-align: center;";
    conn->send(components::message_builder::load_component(container));
    
    // Create title
    components::component title("title", "h1");
    title.parent_id = "container";
    title.text_content = "Counter Demo";
    conn->send(components::message_builder::load_component(title));
    
    // Create description
    components::component desc("desc", "p");
    desc.parent_id = "container";
    desc.text_content = "Click the button to increment the counter!";
    desc.style = "margin: 10px 0; color: #666;";
    conn->send(components::message_builder::load_component(desc));
    
    // Create button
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
    if (action == "click" && component_id == "counter-btn") {
        state.counter++;
        
        // Send update to client
        std::unordered_map<std::string, std::string> updates;
        updates["textContent"] = "Count: " + std::to_string(state.counter);
        
        auto msg = components::message_builder::update_component("counter-btn", updates);
        conn->send(msg);
        
        std::cout << "Counter: " << state.counter << std::endl;
    }
}

} // namespace demo
} // namespace streaming