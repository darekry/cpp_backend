// src/apps/default_app.cpp
// Default application with Counter + Echo view switching
// Built into apps/default.so

#include "../app/app_api.h"
#include "../app/app_helpers.hpp"
#include "../binary/message_builders.hpp"
#include <iostream>
#include <cstring>
#include <string>

using namespace streaming;

// =============================================================================
// Application State
// =============================================================================

struct default_state {
    int current_view = 0;  // 0 = counter, 1 = echo
    
    // Counter view state
    int counter = 0;
    
    // Echo view state
    char last_input[256] = "";
};

// =============================================================================
// Helper: Remove component (for view switching)
// =============================================================================

static void remove_component(app_context_t* ctx, const char* id) {
    auto conn = app::get_connection(ctx);
    auto msg = binary::build_remove_component(id);
    conn->send_binary(msg);
}

// =============================================================================
// View: Counter
// =============================================================================

static void init_counter_view(app_context_t* ctx, default_state* s) {
    // Container
    app::send_element(ctx, ui::elements::div("view-container")
        .parent("app")
        .style("padding: 20px; text-align: center;"));
    
    // Title
    app::send_element(ctx, ui::elements::h2("view-title")
        .parent("view-container")
        .text("Counter View"));
    
    // Description
    app::send_element(ctx, ui::elements::p("view-desc")
        .parent("view-container")
        .text("Click the button to increment the counter!")
        .style("margin: 10px 0; color: #666;"));
    
    // Counter button with data-id for binary DATA_UPDATE
    app::send_element(ctx, ui::elements::button("counter-btn")
        .parent("view-container")
        .text("Count: " + std::to_string(s->counter))
        .attr("data-id", "0")  // Binary data binding ID
        .style("padding: 12px 24px; font-size: 16px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer; margin: 10px;")
        .on("click"));
    
    // Switch to Echo button
    app::send_element(ctx, ui::elements::button("switch-to-echo-btn")
        .parent("view-container")
        .text("Switch to Echo")
        .style("padding: 12px 24px; font-size: 16px; background: #6c757d; color: white; border: none; border-radius: 4px; cursor: pointer; margin: 10px;")
        .on("click"));
    
    std::cout << "[default_app] Counter view initialized" << std::endl;
}

static void handle_counter_action(app_context_t* ctx, default_state* s,
                                  const char* component_id, const char* action) {
    if (strcmp(action, "click") != 0) return;
    
    if (strcmp(component_id, "counter-btn") == 0) {
        s->counter++;
        // Send binary DATA_UPDATE with counter value (data_id = 0)
        app::send_data_update_int32(ctx, 0, s->counter);
        std::cout << "[default_app] Counter: " << s->counter << " (via DATA_UPDATE)" << std::endl;
        
        // Execute script when counter reaches 10
        if (s->counter == 10) {
            auto conn = app::get_connection(ctx);
            auto msg = binary::build_execute_script("alert('10!')");
            conn->send_binary(msg);
            std::cout << "[default_app] Sent EXECUTE_SCRIPT: alert('10!')" << std::endl;
        }
    }
}

// =============================================================================
// View: Echo
// =============================================================================

static void init_echo_view(app_context_t* ctx, default_state* s) {
    // Container
    app::send_element(ctx, ui::elements::div("view-container")
        .parent("app")
        .style("padding: 20px; text-align: center;"));
    
    // Title
    app::send_element(ctx, ui::elements::h2("view-title")
        .parent("view-container")
        .text("Echo View"));
    
    // Description
    app::send_element(ctx, ui::elements::p("view-desc")
        .parent("view-container")
        .text("Type something in the input field below:")
        .style("margin: 10px 0; color: #666;"));
    
    // Input field
    app::send_element(ctx, ui::elements::input("echo-input")
        .parent("view-container")
        .attr("type", "text")
        .attr("placeholder", "Type something...")
        .style("padding: 12px; font-size: 16px; border: 1px solid #ccc; border-radius: 4px; width: 300px; margin: 10px;")
        .on("input"));
    
    // Output div
    std::string output_text = "You typed: ";
    if (s->last_input[0] != '\0') {
        output_text += s->last_input;
    }
    
    app::send_element(ctx, ui::elements::div("echo-output")
        .parent("view-container")
        .style("margin-top: 20px; padding: 15px; background: #f5f5f5; border-radius: 4px; min-height: 24px;")
        .text(output_text));
    
    // Switch to Counter button
    app::send_element(ctx, ui::elements::button("switch-to-counter-btn")
        .parent("view-container")
        .text("Switch to Counter")
        .style("padding: 12px 24px; font-size: 16px; background: #6c757d; color: white; border: none; border-radius: 4px; cursor: pointer; margin-top: 20px;")
        .on("click"));
    
    std::cout << "[default_app] Echo view initialized" << std::endl;
}

static void handle_echo_action(app_context_t* ctx, default_state* s,
                               const char* component_id, const char* action,
                               const char* data) {
    if (strcmp(component_id, "echo-input") == 0 && strcmp(action, "input") == 0) {
        // Extract value from data (binary protocol sends raw value)
        std::string value = data ? data : "";
        
        // Try to extract from JSON if present
        if (data && data[0] == '{') {
            size_t pos = std::string(data).find("\"value\"");
            if (pos != std::string::npos) {
                size_t start = std::string(data).find("\"", pos + 8) + 1;
                size_t end = std::string(data).find("\"", start);
                if (start != std::string::npos && end != std::string::npos) {
                    value = std::string(data).substr(start, end - start);
                }
            }
        }
        
        // Truncate if too long
        if (value.length() >= 255) {
            value = value.substr(0, 254);
        }
        
        // Store in state
        strncpy(s->last_input, value.c_str(), 255);
        s->last_input[255] = '\0';
        
        // Update output
        app::update_text(ctx, "echo-output", 
                        ("You typed: " + value).c_str());
        
        std::cout << "[default_app] Echo: " << value << std::endl;
    }
}

// =============================================================================
// View Switching
// =============================================================================

static void switch_to_echo(app_context_t* ctx, default_state* s) {
    // Clear current view
    remove_component(ctx, "view-container");
    
    // Update state
    s->current_view = 1;
    
    // Init new view
    init_echo_view(ctx, s);
    
    std::cout << "[default_app] Switched to Echo view" << std::endl;
}

static void switch_to_counter(app_context_t* ctx, default_state* s) {
    // Clear current view
    remove_component(ctx, "view-container");
    
    // Update state
    s->current_view = 0;
    
    // Init new view
    init_counter_view(ctx, s);
    
    std::cout << "[default_app] Switched to Counter view" << std::endl;
}

// =============================================================================
// C API Implementation
// =============================================================================

extern "C" {

const char* app_get_name() {
    return "default";
}

uint32_t app_get_api_version() {
    return (APP_API_VERSION_MAJOR << 16) | APP_API_VERSION_MINOR;
}

app_state_t app_create_state() {
    return new default_state();
}

void app_destroy_state(app_state_t state) {
    delete static_cast<default_state*>(state);
}

void app_init_ui(app_context_t* ctx, app_state_t state) {
    auto* s = static_cast<default_state*>(state);
    
    // Main container
    app::send_element(ctx, ui::elements::div("main-container")
        .parent("app")
        .style("max-width: 600px; margin: 0 auto; font-family: Arial, sans-serif;"));
    
    // App title
    app::send_element(ctx, ui::elements::h1("app-title")
        .parent("main-container")
        .text("Default App")
        .style("text-align: center; color: #333; margin-bottom: 20px;"));
    
    // View navigation buttons
    app::send_element(ctx, ui::elements::div("nav-container")
        .parent("main-container")
        .style("display: flex; justify-content: center; gap: 10px; margin-bottom: 20px;"));
    
    app::send_element(ctx, ui::elements::button("nav-counter-btn")
        .parent("nav-container")
        .text("Counter")
        .style("padding: 8px 16px; font-size: 14px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer;")
        .on("click"));
    
    app::send_element(ctx, ui::elements::button("nav-echo-btn")
        .parent("nav-container")
        .text("Echo")
        .style("padding: 8px 16px; font-size: 14px; background: #28a745; color: white; border: none; border-radius: 4px; cursor: pointer;")
        .on("click"));
    
    // Initialize current view
    if (s->current_view == 0) {
        init_counter_view(ctx, s);
    } else {
        init_echo_view(ctx, s);
    }
    
    std::cout << "[default_app] UI initialized, view: " 
              << (s->current_view == 0 ? "counter" : "echo") << std::endl;
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                       const char* component_id, const char* action,
                       const char* data) {
    auto* s = static_cast<default_state*>(state);
    
    // Navigation buttons (work from any view)
    if (strcmp(action, "click") == 0) {
        if (strcmp(component_id, "nav-counter-btn") == 0) {
            if (s->current_view != 0) {
                switch_to_counter(ctx, s);
            }
            return;
        }
        if (strcmp(component_id, "nav-echo-btn") == 0) {
            if (s->current_view != 1) {
                switch_to_echo(ctx, s);
            }
            return;
        }
    }
    
    // View-specific actions
    if (s->current_view == 0) {
        // Counter view
        handle_counter_action(ctx, s, component_id, action);
    } else {
        // Echo view
        handle_echo_action(ctx, s, component_id, action, data);
    }
}

} // extern "C"