// src/apps/default/default_app.cpp
// Default application with Counter + Echo view switching
// Built into apps/default.so

#include "../../app/app_api.h"
#include "../../app/app_helpers.hpp"
#include "../../binary/message_builders.hpp"
#include "../../binary/user_action.hpp"
#include <iostream>
#include <cstring>
#include <string>

using namespace streaming;

// =============================================================================
// Component numeric IDs for fast routing (v1.5)
// =============================================================================

enum ComponentId : uint32_t {
    CID_NONE = 0,              // 0 = not assigned
    CID_COUNTER_BTN = 1,
    CID_SWITCH_ECHO_BTN = 2,
    CID_SWITCH_COUNTER_BTN = 3,
    CID_ECHO_INPUT = 4,
    CID_AGREE_CHECKBOX = 5,
    CID_CATEGORY_SELECT = 6,
    CID_VOLUME_SLIDER = 7,
    CID_NAV_COUNTER_BTN = 8,
    CID_NAV_ECHO_BTN = 9,
    CID_NAV_NEW_UI_BTN = 10,
    CID_SWITCH_COUNTER_FROM_NEW = 11,
    // Elements that receive updates (v1.5)
    CID_VIEW_CONTAINER = 100,   // For view switching (REMOVE_COMPONENT)
    CID_ECHO_OUTPUT = 101,      // echo-output div
    CID_CHECKBOX_STATUS = 102,  // checkbox-status span
    CID_SELECT_STATUS = 103,    // select-status span
    CID_VOLUME_VALUE = 104,     // volume-value span
    CID_PROGRESS_VALUE = 105,   // progress-value span
    CID_DEMO_PROGRESS = 106     // demo-progress element
};

// =============================================================================
// Data binding IDs for binary DATA_UPDATE (v1.5)
// =============================================================================

enum DataId : uint16_t {
    DATA_ID_COUNTER = 0,
};

// =============================================================================
// Application State
// =============================================================================
// Application State
// =============================================================================

struct default_state {
    int current_view = 0;  // 0 = counter, 1 = echo, 2 = new UI elements
    
    // Counter view state
    int counter = 0;
    
    // Echo view state
    char last_input[256] = "";
    
    // New UI elements state
    bool checkbox_checked = false;
    char selected_category[64] = "sports";
    int volume_value = 50;
};

// =============================================================================
// Helper: Remove component (for view switching)
// =============================================================================

// Remove component by numeric_id (v1.5)
static void remove_component(app_context_t* ctx, uint32_t numeric_id) {
    auto msg = binary::build_remove_component(numeric_id);
    app::send_binary(ctx, msg);  // Transparent TLS/non-TLS
}

// =============================================================================
// View: Counter
// =============================================================================

static void init_counter_view(app_context_t* ctx, default_state* s) {
    // Container (v1.5: numeric_id for REMOVE_COMPONENT)
    app::send_element(ctx, ui::elements::div("view-container")
        .parent("app")
        .numeric_id(CID_VIEW_CONTAINER)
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
        .numeric_id(CID_COUNTER_BTN)  // v1.5: Fast routing ID
        .text("Count: " + std::to_string(s->counter))
        .data_id(DATA_ID_COUNTER)  // Binary data binding ID
        .style("padding: 12px 24px; font-size: 16px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer; margin: 10px;")
        .on("click"));
    
    // Switch to Echo button
    app::send_element(ctx, ui::elements::button("switch-to-echo-btn")
        .parent("view-container")
        .numeric_id(CID_SWITCH_ECHO_BTN)  // v1.5: Fast routing ID
        .text("Switch to Echo")
        .style("padding: 12px 24px; font-size: 16px; background: #6c757d; color: white; border: none; border-radius: 4px; cursor: pointer; margin: 10px;")
        .on("click"));
}

static void handle_counter_action(app_context_t* ctx, default_state* s,
                                  uint32_t numeric_id, uint8_t action) {
    if (action != APP_ACTION_CLICK) return;
    
    // Fast routing by numeric_id (v1.5)
    switch (numeric_id) {
        case CID_COUNTER_BTN:
            s->counter++;
            // Send binary DATA_UPDATE with counter value
            app::send_data_update_int32(ctx, DATA_ID_COUNTER, s->counter);
            
            // Execute script when counter reaches 10
            if (s->counter == 10) {
                auto msg = binary::build_execute_script("alert('10!')");
                app::send_binary(ctx, msg);  // Transparent TLS/non-TLS
            }
            break;
        default:
            // Unknown component - ignore
            break;
    }
}

// =============================================================================
// View: Echo
// =============================================================================

static void init_echo_view(app_context_t* ctx, default_state* s) {
    // Container (v1.5: numeric_id for REMOVE_COMPONENT)
    app::send_element(ctx, ui::elements::div("view-container")
        .parent("app")
        .numeric_id(CID_VIEW_CONTAINER)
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
        .numeric_id(CID_ECHO_INPUT)  // v1.5: Fast routing ID
        .attr("type", "text")
        .attr("placeholder", "Type something...")
        .style("padding: 12px; font-size: 16px; border: 1px solid #ccc; border-radius: 4px; width: 300px; margin: 10px;")
        .on("input"));
    
    // Output div (v1.5: numeric_id for update_text())
    std::string output_text = "You typed: ";
    if (s->last_input[0] != '\0') {
        output_text += s->last_input;
    }
    
    app::send_element(ctx, ui::elements::div("echo-output")
        .parent("view-container")
        .numeric_id(CID_ECHO_OUTPUT)  // v1.5: for update_text()
        .style("margin-top: 20px; padding: 15px; background: #f5f5f5; border-radius: 4px; min-height: 24px;")
        .text(output_text));
    
    // Switch to Counter button
    app::send_element(ctx, ui::elements::button("switch-to-counter-btn")
        .parent("view-container")
        .numeric_id(CID_SWITCH_COUNTER_BTN)  // v1.5: Fast routing ID
        .text("Switch to Counter")
        .style("padding: 12px 24px; font-size: 16px; background: #6c757d; color: white; border: none; border-radius: 4px; cursor: pointer; margin-top: 20px;")
        .on("click"));
    
    std::cout << "[default_app] Echo view initialized" << std::endl;
}

static void handle_echo_action(app_context_t* ctx, default_state* s,
                               uint32_t numeric_id, uint8_t action,
                               const char* data) {
    // Fast routing by numeric_id (v1.5)
    if (numeric_id == CID_ECHO_INPUT && action == APP_ACTION_INPUT) {
        // Parse binary ValueMap and extract "value" as string (Binary First principle)
        std::string value = app::get_action_string(data, "value", "");
        
        // Truncate if too long
        if (value.length() >= 255) {
            value = value.substr(0, 254);
        }
        
        // Store in state
        strncpy(s->last_input, value.c_str(), 255);
        s->last_input[255] = '\0';
        
        // Update output (v1.5: use numeric_id)
        app::update_text(ctx, CID_ECHO_OUTPUT,
                        ("You typed: " + value).c_str());
    }
}

// =============================================================================
// View: New UI Elements Demo
// =============================================================================

static void init_new_ui_view(app_context_t* ctx, default_state* s) {
    // Container (v1.5: numeric_id for REMOVE_COMPONENT)
    app::send_element(ctx, ui::elements::div("view-container")
        .parent("app")
        .numeric_id(CID_VIEW_CONTAINER)
        .style("padding: 20px; text-align: center;"));
    
    // Title
    app::send_element(ctx, ui::elements::h2("view-title")
        .parent("view-container")
        .text("New UI Elements Demo"));
    
    // Description
    app::send_element(ctx, ui::elements::p("view-desc")
        .parent("view-container")
        .text("Demonstrating checkbox, select, range slider, and progress bar.")
        .style("margin: 10px 0; color: #666;"));
    
    // === Checkbox Demo ===
    app::send_element(ctx, ui::element("checkbox-row", "div")
        .parent("view-container")
        .style("margin: 15px 0; display: flex; justify-content: center; align-items: center; gap: 10px;"));
    
    app::send_element(ctx, ui::element("checkbox-label", "label")
        .parent("checkbox-row")
        .text("Agree to terms: ")
        .style("font-size: 14px;"));
    
    app::send_element(ctx, ui::element("agree-checkbox", "input")
        .parent("checkbox-row")
        .numeric_id(CID_AGREE_CHECKBOX)  // v1.5: Fast routing ID
        .attr("type", "checkbox")
        .checked(s->checkbox_checked)
        .style("width: 18px; height: 18px; cursor: pointer;")
        .on("change"));
    
    app::send_element(ctx, ui::element("checkbox-status", "span")
        .parent("checkbox-row")
        .numeric_id(CID_CHECKBOX_STATUS)  // v1.5: for update_text()
        .text(s->checkbox_checked ? "✓ Agreed" : "✗ Not agreed")
        .style("font-size: 14px; color: #666;"));
    
    // === Select Demo ===
    app::send_element(ctx, ui::element("select-row", "div")
        .parent("view-container")
        .style("margin: 15px 0; display: flex; justify-content: center; align-items: center; gap: 10px;"));
    
    app::send_element(ctx, ui::element("select-label", "label")
        .parent("select-row")
        .text("Category: ")
        .style("font-size: 14px;"));
    
    app::send_element(ctx, ui::element("category-select", "select")
        .parent("select-row")
        .numeric_id(CID_CATEGORY_SELECT)  // v1.5: Fast routing ID
        .options({
            {"news", "News", strcmp(s->selected_category, "news") == 0, false},
            {"sports", "Sports", strcmp(s->selected_category, "sports") == 0, false},
            {"tech", "Tech", strcmp(s->selected_category, "tech") == 0, false}
        })
        .style("padding: 8px 12px; font-size: 14px; border: 1px solid #ccc; border-radius: 4px; cursor: pointer;")
        .on("change"));
    
    app::send_element(ctx, ui::element("select-status", "span")
        .parent("select-row")
        .numeric_id(CID_SELECT_STATUS)  // v1.5: for update_text()
        .text(("Selected: " + std::string(s->selected_category)).c_str())
        .style("font-size: 14px; color: #666;"));
    
    // === Range Slider Demo ===
    app::send_element(ctx, ui::element("range-row", "div")
        .parent("view-container")
        .style("margin: 15px 0; display: flex; justify-content: center; align-items: center; gap: 10px;"));
    
    app::send_element(ctx, ui::element("range-label", "label")
        .parent("range-row")
        .text("Volume: ")
        .style("font-size: 14px;"));
    
    app::send_element(ctx, ui::element("volume-slider", "input")
        .parent("range-row")
        .numeric_id(CID_VOLUME_SLIDER)  // v1.5: Fast routing ID
        .attr("type", "range")
        .min(0.0)
        .max(100.0)
        .step(1.0)
        .value(static_cast<double>(s->volume_value))
        .style("width: 200px; cursor: pointer;")
        .on("input"));
    
    app::send_element(ctx, ui::element("volume-value", "span")
        .parent("range-row")
        .numeric_id(CID_VOLUME_VALUE)  // v1.5: for update_text()
        .text((std::to_string(s->volume_value) + "%").c_str())
        .style("font-size: 14px; color: #666; min-width: 50px;"));
    
    // === Progress Bar Demo ===
    app::send_element(ctx, ui::element("progress-row", "div")
        .parent("view-container")
        .style("margin: 15px 0; display: flex; justify-content: center; align-items: center; gap: 10px;"));
    
    app::send_element(ctx, ui::element("progress-label", "label")
        .parent("progress-row")
        .text("Progress: ")
        .style("font-size: 14px;"));
    
    app::send_element(ctx, ui::element("demo-progress", "progress")
        .parent("progress-row")
        .numeric_id(CID_DEMO_PROGRESS)  // v1.5: for build_update_component_value_double()
        .attr("max", "100")
        .value(static_cast<double>(s->volume_value))
        .style("width: 200px; height: 20px;"));
    
    app::send_element(ctx, ui::element("progress-value", "span")
        .parent("progress-row")
        .numeric_id(CID_PROGRESS_VALUE)  // v1.5: for update_text()
        .text((std::to_string(s->volume_value) + "%").c_str())
        .style("font-size: 14px; color: #666; min-width: 50px;"));
    
    // Navigation buttons
    app::send_element(ctx, ui::elements::button("switch-to-counter-from-new")
        .parent("view-container")
        .numeric_id(CID_SWITCH_COUNTER_FROM_NEW)  // v1.5: Fast routing ID
        .text("Back to Counter")
        .style("padding: 12px 24px; font-size: 16px; background: #6c757d; color: white; border: none; border-radius: 4px; cursor: pointer; margin-top: 20px; margin-right: 10px;")
        .on("click"));
    
    std::cout << "[default_app] New UI Elements view initialized" << std::endl;
}

static void handle_new_ui_action(app_context_t* ctx, default_state* s,
                                uint32_t numeric_id, uint8_t action,
                                const char* data) {
    // Parse binary data map using helper function
    ValueMap data_map = parse_action_data_binary(data);
    
    // Fast routing by numeric_id (v1.5)
    switch (numeric_id) {
        case CID_AGREE_CHECKBOX:
            if (action == APP_ACTION_CHANGE) {
                // Read "checked" as boolean from binary map
                s->checkbox_checked = get_map_bool(data_map, "checked", !s->checkbox_checked);
                app::update_text(ctx, CID_CHECKBOX_STATUS,
                                s->checkbox_checked ? "✓ Agreed" : "✗ Not agreed");
                std::cout << "[default_app] Checkbox: " << (s->checkbox_checked ? "checked" : "unchecked") << std::endl;
            }
            break;
            
        case CID_CATEGORY_SELECT:
            if (action == APP_ACTION_CHANGE) {
                // Read "value" as string from binary map
                std::string value = get_map_string(data_map, "value", "sports");
                
                // Store in state
                strncpy(s->selected_category, value.c_str(), 63);
                s->selected_category[63] = '\0';
                
                // Update status (v1.5: use numeric_id)
                app::update_text(ctx, CID_SELECT_STATUS,
                                ("Selected: " + std::string(s->selected_category)).c_str());
                std::cout << "[default_app] Select: " << s->selected_category << std::endl;
            }
            break;
            
        case CID_VOLUME_SLIDER:
            if (action == APP_ACTION_INPUT) {
                // Read "valueAsNumber" as double from binary map (frontend sends float64)
                double value_double = get_map_float64(data_map, "valueAsNumber", 50.0);
                
                // Clamp value
                int value = static_cast<int>(value_double);
                if (value < 0) value = 0;
                if (value > 100) value = 100;
                s->volume_value = value;
                
                // Update displays (v1.5: use numeric_id)
                app::update_text(ctx, CID_VOLUME_VALUE,
                                (std::to_string(value) + "%").c_str());
                app::update_text(ctx, CID_PROGRESS_VALUE,
                                (std::to_string(value) + "%").c_str());
                
                // Update progress bar value (v1.5: use numeric_id)
                auto msg = binary::build_update_component_value_double(CID_DEMO_PROGRESS, static_cast<double>(value));
                app::send_binary(ctx, msg);
                
                std::cout << "[default_app] Volume: " << value << std::endl;
            }
            break;
            
        default:
            // Unknown component - ignore
            break;
    }
}

// =============================================================================
// View Switching
// =============================================================================

static void switch_to_echo(app_context_t* ctx, default_state* s) {
    // Clear current view (v1.5: use numeric_id)
    remove_component(ctx, CID_VIEW_CONTAINER);
    
    // Update state
    s->current_view = 1;
    
    // Init new view
    init_echo_view(ctx, s);
    
    std::cout << "[default_app] Switched to Echo view" << std::endl;
}

static void switch_to_counter(app_context_t* ctx, default_state* s) {
    // Clear current view (v1.5: use numeric_id)
    remove_component(ctx, CID_VIEW_CONTAINER);
    
    // Update state
    s->current_view = 0;
    
    // Init new view
    init_counter_view(ctx, s);
    
    std::cout << "[default_app] Switched to Counter view" << std::endl;
}

static void switch_to_new_ui(app_context_t* ctx, default_state* s) {
    // Clear current view (v1.5: use numeric_id)
    remove_component(ctx, CID_VIEW_CONTAINER);
    
    // Update state
    s->current_view = 2;
    
    // Init new view
    init_new_ui_view(ctx, s);
    
    std::cout << "[default_app] Switched to New UI Elements view" << std::endl;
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
        .numeric_id(CID_NAV_COUNTER_BTN)  // v1.5: Fast routing ID
        .text("Counter")
        .style("padding: 8px 16px; font-size: 14px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer;")
        .on("click"));
    
    app::send_element(ctx, ui::elements::button("nav-echo-btn")
        .parent("nav-container")
        .numeric_id(CID_NAV_ECHO_BTN)  // v1.5: Fast routing ID
        .text("Echo")
        .style("padding: 8px 16px; font-size: 14px; background: #28a745; color: white; border: none; border-radius: 4px; cursor: pointer;")
        .on("click"));
    
    app::send_element(ctx, ui::elements::button("nav-new-ui-btn")
        .parent("nav-container")
        .numeric_id(CID_NAV_NEW_UI_BTN)  // v1.5: Fast routing ID
        .text("New UI")
        .style("padding: 8px 16px; font-size: 14px; background: #ffc107; color: black; border: none; border-radius: 4px; cursor: pointer;")
        .on("click"));
    
    // Initialize current view
    if (s->current_view == 0) {
        init_counter_view(ctx, s);
    } else if (s->current_view == 1) {
        init_echo_view(ctx, s);
    } else {
        init_new_ui_view(ctx, s);
    }
    
    std::cout << "[default_app] UI initialized, view: " 
              << (s->current_view == 0 ? "counter" : (s->current_view == 1 ? "echo" : "new-ui")) 
              << std::endl;
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                       uint32_t numeric_id,
                       uint8_t action, const char* data) {
    auto* s = static_cast<default_state*>(state);
    
    // Fast routing by numeric_id (v1.5) - navigation buttons work from any view
    if (action == APP_ACTION_CLICK) {
        switch (numeric_id) {
            case CID_NAV_COUNTER_BTN:
                if (s->current_view != 0) {
                    switch_to_counter(ctx, s);
                }
                return;
                
            case CID_NAV_ECHO_BTN:
                if (s->current_view != 1) {
                    switch_to_echo(ctx, s);
                }
                return;
                
            case CID_NAV_NEW_UI_BTN:
                if (s->current_view != 2) {
                    switch_to_new_ui(ctx, s);
                }
                return;
                
            case CID_SWITCH_COUNTER_FROM_NEW:
                switch_to_counter(ctx, s);
                return;
                
            case CID_SWITCH_ECHO_BTN:
                // From counter view
                if (s->current_view == 0) {
                    switch_to_echo(ctx, s);
                }
                return;
                
            case CID_SWITCH_COUNTER_BTN:
                // From echo view
                if (s->current_view == 1) {
                    switch_to_counter(ctx, s);
                }
                return;
                
            default:
                // Not a navigation button - continue to view-specific handling
                break;
        }
    }
    
    // View-specific actions (fast routing by numeric_id)
    if (s->current_view == 0) {
        // Counter view
        handle_counter_action(ctx, s, numeric_id, action);
    } else if (s->current_view == 1) {
        // Echo view
        handle_echo_action(ctx, s, numeric_id, action, data);
    } else {
        // New UI Elements view
        handle_new_ui_action(ctx, s, numeric_id, action, data);
    }
}

} // extern "C"