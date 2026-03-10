#include "counter_demo.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include <iostream>

namespace streaming {
namespace demo {

std::string counter_demo::name() const {
    return "counter";
}

void counter_demo::init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) {
    // Container - root element attached to 'app'
    ui::elements::div("container")
        .parent("app")
        .class_("container")
        .style("padding: 20px; text-align: center;")
        .send(conn);
    
    // Title - static heading
    ui::elements::h1("title")
        .parent("container")
        .text("Counter Demo")
        .send(conn);
    
    // Description paragraph with styling
    ui::elements::p("desc")
        .parent("container")
        .text("Click the button to increment the counter!")
        .style("margin: 10px 0; color: #666;")
        .send(conn);
    
    // Counter button with click event
    ui::elements::button("counter-btn")
        .parent("container")
        .class_("btn")
        .text("Count: " + std::to_string(state.counter))
        .style("padding: 12px 24px; font-size: 16px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer;")
        .on("click")
        .send(conn);
    
    std::cout << "[BINARY] Counter demo UI initialized" << std::endl;
}

void counter_demo::handle_action(
    std::shared_ptr<ws::connection> conn,
    demo_state& state,
    const std::string& component_id,
    const std::string& action,
    const std::string& data
) {
    // Route by component_id
    if (action == "click" && component_id == "counter-btn") {
        state.counter++;
        
        // Delta update using fluent API
        ui::update_text(conn, "counter-btn", "Count: " + std::to_string(state.counter));
        
        std::cout << "[BINARY] Counter: " << state.counter << std::endl;
    }
}

} // namespace demo
} // namespace streaming