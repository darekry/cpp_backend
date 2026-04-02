// src/apps/mars_base/mars_base_app.cpp
// Mars Base Simulator - Idle game with MMO elements
// Built into apps/mars_base.so

#include "../../app/app_api.h"
#include "../../app/app_helpers.hpp"
#include "../../binary/message_builders.hpp"
#include <iostream>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include <array>
#include <chrono>
#include <thread>
#include <atomic>
#include <shared_mutex>
#include <algorithm>
#include <cmath>

using namespace streaming;

// =============================================================================
// Constants
// =============================================================================

constexpr uint32_t TICK_INTERVAL_MS = 1000;  // 1 second
constexpr uint32_t TICKS_PER_HOUR = 3600;
constexpr size_t MAX_EVENT_LOG_SIZE = 50;
constexpr size_t GRID_WIDTH = 10;
constexpr size_t GRID_HEIGHT = 6;

// CSS Styles
constexpr const char* STYLE_CONTAINER = "max-width: 1200px; margin: 0 auto; padding: 20px; font-family: Arial, sans-serif; background: #0f0f1a; min-height: 100vh;";
constexpr const char* STYLE_HEADER = "display: flex; justify-content: space-between; align-items: center; padding: 15px 0; border-bottom: 1px solid #2a2a4a; margin-bottom: 20px;";
constexpr const char* STYLE_DASHBOARD = "display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; padding: 15px; background: #1a1a2e; border-radius: 8px; margin-bottom: 20px;";
constexpr const char* STYLE_RESOURCE_ITEM = "padding: 12px; background: #16213e; border-radius: 6px; text-align: center;";
constexpr const char* STYLE_RESOURCE_LABEL = "display: block; color: #888; font-size: 12px; margin-bottom: 4px;";
constexpr const char* STYLE_RESOURCE_VALUE = "display: block; color: white; font-size: 20px; font-weight: bold;";
constexpr const char* STYLE_RESOURCE_RATE = "display: block; color: #4ade80; font-size: 11px; margin-top: 4px;";
constexpr const char* STYLE_BUILD_PANEL = "padding: 15px; background: #1a1a2e; border-radius: 8px; margin-bottom: 20px;";
constexpr const char* STYLE_BUILD_BTN = "display: block; width: 100%; padding: 10px; margin: 5px 0; background: #0f3460; color: white; border: none; border-radius: 4px; cursor: pointer; text-align: left; font-size: 14px;";
constexpr const char* STYLE_BUILD_BTN_DISABLED = "display: block; width: 100%; padding: 10px; margin: 5px 0; background: #2a2a3a; color: #666; border: none; border-radius: 4px; text-align: left; font-size: 14px; cursor: not-allowed;";
constexpr const char* STYLE_GRID = "display: grid; grid-template-columns: repeat(10, 40px); gap: 4px; padding: 15px; background: #1a1a2e; border-radius: 8px; justify-content: center; margin-bottom: 20px;";
constexpr const char* STYLE_GRID_CELL = "width: 40px; height: 40px; background: #16213e; border-radius: 4px; display: flex; align-items: center; justify-content: center; font-size: 18px; cursor: pointer; transition: background 0.2s;";
constexpr const char* STYLE_EVENT_LOG = "height: 120px; overflow-y: auto; padding: 10px; background: #1a1a2e; border-radius: 8px; margin-bottom: 20px;";
constexpr const char* STYLE_EVENT_ENTRY = "padding: 4px 8px; margin: 2px 0; background: #16213e; border-radius: 3px; font-size: 12px; color: #a0a0a0;";
constexpr const char* STYLE_PLAYER_LIST = "padding: 15px; background: #1a1a2e; border-radius: 8px;";
constexpr const char* STYLE_PLAYER_ITEM = "padding: 6px 0; border-bottom: 1px solid #2a2a4a; font-size: 13px; color: #ccc;";

// =============================================================================
// Enums
// =============================================================================

enum StructureType : uint8_t {
    STRUCTURE_HABITAT = 0,
    STRUCTURE_SOLAR_PANEL = 1,
    STRUCTURE_WATER_EXTRACTOR = 2,
    STRUCTURE_OXYGEN_GENERATOR = 3,
    STRUCTURE_MINING_RIG = 4,
    STRUCTURE_GREENHOUSE = 5,
    STRUCTURE_STORAGE = 6,
    STRUCTURE_COUNT = 7,
    STRUCTURE_NONE = 255
};

enum EventType : uint8_t {
    EVENT_METEOR_STORM = 0,
    EVENT_SOLAR_FLARE = 1,
    EVENT_DUST_STORM = 2,
    EVENT_SUPPLY_DROP = 3
};

// Component IDs for fast routing (API v1.5)
enum ComponentId : uint32_t {
    CID_BUILD_BTN_BASE = 20  // Build buttons: 20 + structure_type (0-6) = 20-26
};

// =============================================================================
// Data Structures
// =============================================================================

struct Resources {
    double energy = 100.0;
    double water = 50.0;
    double oxygen = 80.0;
    double minerals = 200.0;
    double food = 30.0;
    uint32_t storage_capacity = 1000;
};

struct StructureInfo {
    uint16_t count = 0;
    uint8_t level = 1;
    double total_production = 0.0;
};

struct ActiveEvent {
    EventType type;
    uint64_t start_time;
    uint64_t end_time;
};

struct BaseState {
    Resources resources;
    std::array<StructureInfo, STRUCTURE_COUNT> structures;
    uint32_t population = 0;
    uint32_t population_capacity = 0;
    std::vector<ActiveEvent> active_events;
    std::array<std::array<StructureType, GRID_WIDTH>, GRID_HEIGHT> grid;
    uint32_t next_grid_x = 0;
    uint32_t next_grid_y = 0;
};

struct PlayerStats {
    std::string nick;
    uint32_t structures_built = 0;
    double minerals_contributed = 0.0;
    uint64_t joined_at = 0;
};

struct mars_state {
    std::string session_id;
    std::string nick;
    bool initialized = false;
};

struct SessionInfo {
    mars_state* state;
    std::shared_ptr<ws::connection> connection;
};

struct EventLogEntry {
    uint64_t timestamp;
    std::string message;
};

// =============================================================================
// Game Constants
// =============================================================================

// Structure costs (Minerals)
constexpr uint32_t STRUCTURE_COSTS[] = {
    100,  // Habitat
    50,   // Solar Panel
    80,   // Water Extractor
    100,  // Oxygen Generator
    150,  // Mining Rig
    200,  // Greenhouse
    75    // Storage
};

// Base production per hour
constexpr double BASE_PRODUCTION[] = {
    0.0,    // Habitat (doesn't produce)
    10.0,   // Solar Panel -> Energy
    5.0,    // Water Extractor -> Water
    8.0,    // Oxygen Generator -> Oxygen
    20.0,   // Mining Rig -> Minerals
    10.0,   // Greenhouse -> Food
    0.0     // Storage (doesn't produce)
};

// Energy consumption per hour
constexpr double ENERGY_CONSUMPTION[] = {
    0.0,   // Habitat
    0.0,   // Solar Panel (produces)
    5.0,   // Water Extractor
    10.0,  // Oxygen Generator
    15.0,  // Mining Rig
    5.0,   // Greenhouse
    0.0    // Storage
};

// Water consumption per hour (for Greenhouse)
constexpr double WATER_CONSUMPTION[] = {
    0.0,   // Habitat
    0.0,   // Solar Panel
    0.0,   // Water Extractor
    0.0,   // Oxygen Generator
    0.0,   // Mining Rig
    1.0,   // Greenhouse (consumes water)
    0.0    // Storage
};

// Structure names
const char* STRUCTURE_NAMES[] = {
    "Habitat",
    "Solar Panel",
    "Water Extractor",
    "Oxygen Generator",
    "Mining Rig",
    "Greenhouse",
    "Storage"
};

// Structure icons (emoji)
const char* STRUCTURE_ICONS[] = {
    "🏠",  // Habitat
    "☀️",  // Solar Panel
    "💧",  // Water Extractor
    "💨",  // Oxygen Generator
    "⛏️",  // Mining Rig
    "🌱",  // Greenhouse
    "📦"   // Storage
};

// Resource icons
const char* RESOURCE_ICONS[] = {
    "⚡",  // Energy
    "💧",  // Water
    "💨",  // Oxygen
    "💎",  // Minerals
    "🍎",  // Food
    "👥"   // Population
};

// Level multipliers
constexpr double LEVEL_MULTIPLIERS[] = {
    1.0,   // Level 1
    1.5,   // Level 2
    2.0,   // Level 3
    3.0,   // Level 4
    5.0    // Level 5
};

// Upgrade costs
constexpr uint32_t UPGRADE_COSTS[] = {
    0,     // Level 1 (no upgrade)
    200,   // Level 2
    500,   // Level 3
    1000,  // Level 4
    2500   // Level 5
};

// =============================================================================
// Global State (Thread-Safe)
// =============================================================================

static BaseState g_base;
static std::map<std::string, PlayerStats> g_contributions;
static std::map<std::string, SessionInfo> g_sessions;
static std::vector<EventLogEntry> g_event_log;

static std::shared_mutex g_base_mutex;
static std::shared_mutex g_contributions_mutex;
static std::shared_mutex g_sessions_mutex;

static std::thread g_tick_thread;
static std::atomic<bool> g_tick_running{false};
static std::atomic<bool> g_initialized{false};

// =============================================================================
// Helper Functions
// =============================================================================

static uint64_t current_timestamp() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

static std::string format_time(uint64_t timestamp) {
    time_t time = timestamp / 1000;
    struct tm* tm_info = localtime(&time);
    char buffer[16];
    strftime(buffer, sizeof(buffer), "%H:%M:%S", tm_info);
    return std::string(buffer);
}

static std::string format_number(double value) {
    if (value >= 1000000) {
        return std::to_string(static_cast<int>(value / 1000000)) + "M";
    } else if (value >= 1000) {
        return std::to_string(static_cast<int>(value / 1000)) + "K";
    } else {
        return std::to_string(static_cast<int>(value));
    }
}

// =============================================================================
// Game Logic
// =============================================================================

static void recalculate_production() {
    // Called with g_base_mutex already locked
    
    // Reset production rates
    for (auto& structure : g_base.structures) {
        structure.total_production = 0.0;
    }
    
    // Calculate production for each structure type
    for (int i = 0; i < STRUCTURE_COUNT; i++) {
        if (g_base.structures[i].count > 0) {
            double base = BASE_PRODUCTION[i];
            double multiplier = LEVEL_MULTIPLIERS[g_base.structures[i].level - 1];
            g_base.structures[i].total_production = base * g_base.structures[i].count * multiplier;
        }
    }
    
    // Calculate population capacity
    g_base.population_capacity = g_base.structures[STRUCTURE_HABITAT].count;
    
    // Calculate storage capacity
    g_base.resources.storage_capacity = 1000 + g_base.structures[STRUCTURE_STORAGE].count * 100;
}

static void initialize_base() {
    if (g_initialized.exchange(true)) return;
    
    std::unique_lock lock(g_base_mutex);
    
    // Initialize grid
    for (auto& row : g_base.grid) {
        row.fill(STRUCTURE_NONE);
    }
    
    // Initial resources
    g_base.resources = Resources{};
    
    // Initialize structures
    for (auto& structure : g_base.structures) {
        structure = StructureInfo{};
    }
    
    recalculate_production();
    
    std::cout << "[mars_base] Base initialized" << std::endl;
}

static double calculate_energy_production() {
    double production = g_base.structures[STRUCTURE_SOLAR_PANEL].total_production;
    
    // Apply event modifiers
    for (const auto& event : g_base.active_events) {
        if (event.type == EVENT_METEOR_STORM) {
            production *= 0.5;  // -50%
        } else if (event.type == EVENT_SOLAR_FLARE) {
            production *= 2.0;  // +100%
        } else if (event.type == EVENT_DUST_STORM) {
            production *= 0.7;  // -30%
        }
    }
    
    return production;
}

static double calculate_energy_consumption() {
    double consumption = 0.0;
    for (int i = 0; i < STRUCTURE_COUNT; i++) {
        consumption += ENERGY_CONSUMPTION[i] * g_base.structures[i].count;
    }
    return consumption;
}

static double calculate_water_consumption() {
    double consumption = 0.0;
    for (int i = 0; i < STRUCTURE_COUNT; i++) {
        consumption += WATER_CONSUMPTION[i] * g_base.structures[i].count;
    }
    return consumption;
}

static void process_tick() {
    std::unique_lock lock(g_base_mutex);
    
    // 1. Calculate production rates
    double energy_production = calculate_energy_production();
    double energy_consumption = calculate_energy_consumption();
    double water_consumption = calculate_water_consumption();
    
    // 2. Apply production (per tick = per hour / 3600)
    double tick_factor = 1.0 / TICKS_PER_HOUR;
    
    g_base.resources.energy += (energy_production - energy_consumption) * tick_factor;
    g_base.resources.water += g_base.structures[STRUCTURE_WATER_EXTRACTOR].total_production * tick_factor;
    g_base.resources.water -= water_consumption * tick_factor;
    g_base.resources.oxygen += g_base.structures[STRUCTURE_OXYGEN_GENERATOR].total_production * tick_factor;
    g_base.resources.minerals += g_base.structures[STRUCTURE_MINING_RIG].total_production * tick_factor;
    g_base.resources.food += g_base.structures[STRUCTURE_GREENHOUSE].total_production * tick_factor;
    
    // 3. Apply storage limits
    g_base.resources.energy = std::max(0.0, g_base.resources.energy);
    g_base.resources.water = std::max(0.0, std::min(g_base.resources.water, (double)g_base.resources.storage_capacity));
    g_base.resources.oxygen = std::max(0.0, std::min(g_base.resources.oxygen, (double)g_base.resources.storage_capacity));
    g_base.resources.minerals = std::max(0.0, std::min(g_base.resources.minerals, (double)g_base.resources.storage_capacity));
    g_base.resources.food = std::max(0.0, std::min(g_base.resources.food, (double)g_base.resources.storage_capacity));
    
    // 4. Update population
    if (g_base.resources.food > 0 && g_base.population < g_base.population_capacity) {
        g_base.resources.food -= 0.1 * tick_factor;  // Food consumption per population
        g_base.population = std::min(g_base.population + 1, g_base.population_capacity);
    }
    
    // 5. Process events
    uint64_t now = current_timestamp();
    auto it = g_base.active_events.begin();
    while (it != g_base.active_events.end()) {
        if (now >= it->end_time) {
            it = g_base.active_events.erase(it);
        } else {
            ++it;
        }
    }
    
    // 6. Random event trigger (5% chance per tick)
    if (g_base.active_events.empty() && (rand() % 100) < 5) {
        EventType event_type = static_cast<EventType>(rand() % 4);
        uint32_t duration_ms = 20000 + (rand() % 30000);  // 20-50 seconds
        
        ActiveEvent event;
        event.type = event_type;
        event.start_time = now;
        event.end_time = now + duration_ms;
        g_base.active_events.push_back(event);
        
        // Add event log entry
        const char* event_names[] = {"Meteor Storm", "Solar Flare", "Dust Storm", "Supply Drop"};
        std::string message = "Event started: " + std::string(event_names[event_type]);
        g_event_log.push_back({now, message});
        if (g_event_log.size() > MAX_EVENT_LOG_SIZE) {
            g_event_log.erase(g_event_log.begin());
        }
    }
    
    lock.unlock();
}

static void broadcast_tick_update();

static void tick_thread_func() {
    while (g_tick_running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_INTERVAL_MS));
        if (g_tick_running) {
            process_tick();
            broadcast_tick_update();
        }
    }
}

static void start_tick_thread() {
    if (g_tick_running.exchange(true)) return;
    
    g_tick_thread = std::thread(tick_thread_func);
    std::cout << "[mars_base] Tick thread started" << std::endl;
}

static void stop_tick_thread() {
    g_tick_running = false;
    if (g_tick_thread.joinable()) {
        g_tick_thread.join();
    }
    std::cout << "[mars_base] Tick thread stopped" << std::endl;
}

// =============================================================================
// UI Components
// =============================================================================

static void init_header(app_context_t* ctx) {
    // Header container
    app::send_element(ctx, ui::elements::div("header")
        .parent("main-container")
        .style(STYLE_HEADER));
    
    // Title
    app::send_element(ctx, ui::elements::h1("app-title")
        .parent("header")
        .text("🔴 Mars Base Simulator")
        .style("margin: 0; color: #ff6b6b; font-size: 24px;"));
    
    // Player count
    uint32_t player_count = 0;
    {
        std::shared_lock lock(g_sessions_mutex);
        player_count = g_sessions.size();
    }
    
    app::send_element(ctx, ui::elements::span("player-count")
        .parent("header")
        .text("Players: " + std::to_string(player_count))
        .style("color: #888; font-size: 14px;"));
}

static void init_resource_dashboard(app_context_t* ctx) {
    // Dashboard container
    app::send_element(ctx, ui::elements::div("resource-dashboard")
        .parent("main-container")
        .style(STYLE_DASHBOARD));
    
    // Resource items with data-id for fast updates
    struct ResourceInfo {
        const char* id;
        const char* label;
        const char* icon;
        double value;
        double rate;
        int data_id_value;
        int data_id_rate;
    };
    
    std::shared_lock lock(g_base_mutex);
    
    ResourceInfo resources[] = {
        {"energy", "Energy", "⚡", g_base.resources.energy, 
         calculate_energy_production() - calculate_energy_consumption(), 1, 2},
        {"water", "Water", "💧", g_base.resources.water,
         g_base.structures[STRUCTURE_WATER_EXTRACTOR].total_production - calculate_water_consumption(), 3, 4},
        {"oxygen", "Oxygen", "💨", g_base.resources.oxygen,
         g_base.structures[STRUCTURE_OXYGEN_GENERATOR].total_production, 5, 6},
        {"minerals", "Minerals", "💎", g_base.resources.minerals,
         g_base.structures[STRUCTURE_MINING_RIG].total_production, 7, 8},
        {"food", "Food", "🍎", g_base.resources.food,
         g_base.structures[STRUCTURE_GREENHOUSE].total_production, 9, 10},
        {"population", "Population", "👥", (double)g_base.population,
         0.0, 11, 12}
    };
    
    for (const auto& res : resources) {
        std::string item_id = "resource-" + std::string(res.id);
        
        app::send_element(ctx, ui::elements::div(item_id)
            .parent("resource-dashboard")
            .style(STYLE_RESOURCE_ITEM));
        
        app::send_element(ctx, ui::elements::span(item_id + "-label")
            .parent(item_id)
            .text(std::string(res.icon) + " " + res.label)
            .style(STYLE_RESOURCE_LABEL));
        
        app::send_element(ctx, ui::elements::span(item_id + "-value")
            .parent(item_id)
            .attr("data-id", std::to_string(res.data_id_value))
            .text(format_number(res.value))
            .style(STYLE_RESOURCE_VALUE));
        
        std::string rate_text = res.rate >= 0 ? 
            "+" + format_number(res.rate) + "/h" : 
            format_number(res.rate) + "/h";
        std::string rate_style = res.rate >= 0 ? 
            STYLE_RESOURCE_RATE : 
            "display: block; color: #ff6b6b; font-size: 11px; margin-top: 4px;";
        
        app::send_element(ctx, ui::elements::span(item_id + "-rate")
            .parent(item_id)
            .attr("data-id", std::to_string(res.data_id_rate))
            .text(rate_text)
            .style(rate_style));
    }
}

static void init_build_panel(app_context_t* ctx) {
    // Build panel container
    app::send_element(ctx, ui::elements::div("build-panel")
        .parent("main-container")
        .style(STYLE_BUILD_PANEL));
    
    app::send_element(ctx, ui::elements::h3("build-title")
        .parent("build-panel")
        .text("🏗️ Build Structures")
        .style("margin: 0 0 10px 0; color: white;"));
    
    std::shared_lock lock(g_base_mutex);
    
    for (int i = 0; i < STRUCTURE_COUNT; i++) {
        std::string btn_id = "build-btn-" + std::to_string(i);
        std::string text = std::string(STRUCTURE_ICONS[i]) + " " + STRUCTURE_NAMES[i] + 
                          " - " + std::to_string(STRUCTURE_COSTS[i]) + " 💎";
        
        bool can_afford = g_base.resources.minerals >= STRUCTURE_COSTS[i];
        
        app::send_element(ctx, ui::elements::button(btn_id)
            .parent("build-panel")
            .text(text)
            .style(can_afford ? STYLE_BUILD_BTN : STYLE_BUILD_BTN_DISABLED)
            .numeric_id(CID_BUILD_BTN_BASE + i)  // API v1.5: numeric_id = 20 + i
            .on("click"));
    }
}

static void init_base_grid(app_context_t* ctx) {
    // Grid container
    app::send_element(ctx, ui::elements::div("base-grid")
        .parent("main-container")
        .style(STYLE_GRID));
    
    std::shared_lock lock(g_base_mutex);
    
    for (int y = 0; y < GRID_HEIGHT; y++) {
        for (int x = 0; x < GRID_WIDTH; x++) {
            std::string cell_id = "cell-" + std::to_string(y) + "-" + std::to_string(x);
            StructureType type = g_base.grid[y][x];
            
            std::string icon = type != STRUCTURE_NONE ? STRUCTURE_ICONS[type] : "";
            std::string bg_color = type != STRUCTURE_NONE ? "#0f3460" : "#16213e";
            
            app::send_element(ctx, ui::elements::div(cell_id)
                .parent("base-grid")
                .text(icon)
                .style("width: 40px; height: 40px; background: " + bg_color + 
                       "; border-radius: 4px; display: flex; align-items: center; justify-content: center; font-size: 18px;"));
        }
    }
}

static void init_event_log(app_context_t* ctx) {
    // Event log container
    app::send_element(ctx, ui::elements::div("event-log")
        .parent("main-container")
        .style(STYLE_EVENT_LOG));
    
    std::shared_lock lock(g_base_mutex);
    
    for (const auto& entry : g_event_log) {
        std::string entry_id = "event-" + std::to_string(entry.timestamp);
        std::string text = "[" + format_time(entry.timestamp) + "] " + entry.message;
        
        app::send_element(ctx, ui::elements::div(entry_id)
            .parent("event-log")
            .text(text)
            .style(STYLE_EVENT_ENTRY));
    }
}

static void init_player_list(app_context_t* ctx) {
    // Player list container
    app::send_element(ctx, ui::elements::div("player-list")
        .parent("main-container")
        .style(STYLE_PLAYER_LIST));
    
    app::send_element(ctx, ui::elements::h3("player-list-title")
        .parent("player-list")
        .text("👥 Online Players")
        .style("margin: 0 0 10px 0; color: white; font-size: 14px;"));
    
    std::shared_lock sessions_lock(g_sessions_mutex);
    std::shared_lock contributions_lock(g_contributions_mutex);
    
    for (const auto& [session_id, info] : g_sessions) {
        auto contrib_it = g_contributions.find(session_id);
        if (contrib_it != g_contributions.end()) {
            std::string player_id = "player-" + session_id.substr(0, 8);
            std::string text = "🟢 " + contrib_it->second.nick + 
                              " - " + std::to_string(contrib_it->second.structures_built) + " structures";
            
            app::send_element(ctx, ui::elements::div(player_id)
                .parent("player-list")
                .text(text)
                .style(STYLE_PLAYER_ITEM));
        }
    }
}

static void init_active_event_banner(app_context_t* ctx) {
    std::shared_lock lock(g_base_mutex);
    
    if (g_base.active_events.empty()) return;
    
    const auto& event = g_base.active_events[0];
    uint64_t now = current_timestamp();
    uint32_t remaining = (event.end_time - now) / 1000;
    
    const char* event_names[] = {"☄️ Meteor Storm", "☀️ Solar Flare", "🌪️ Dust Storm", "📦 Supply Drop"};
    const char* event_effects[] = {"-50% Energy", "+100% Energy", "-30% Solar", "+500 Minerals"};
    
    app::send_element(ctx, ui::elements::div("event-banner")
        .parent("main-container")
        .style("padding: 15px; background: linear-gradient(90deg, #ff6b6b, #ffa500); border-radius: 8px; color: white; font-weight: bold; text-align: center; margin-bottom: 20px;"));
    
    app::send_element(ctx, ui::elements::span("event-banner-text")
        .parent("event-banner")
        .text(std::string(event_names[event.type]) + " - " + event_effects[event.type] + 
              " - " + std::to_string(remaining) + "s remaining"));
}

// =============================================================================
// Broadcast Functions
// =============================================================================

static void broadcast_tick_update() {
    std::shared_lock sessions_lock(g_sessions_mutex);
    std::shared_lock base_lock(g_base_mutex);
    
    if (g_sessions.empty()) return;
    
    // Prepare resource values
    double energy_rate = calculate_energy_production() - calculate_energy_consumption();
    double water_rate = g_base.structures[STRUCTURE_WATER_EXTRACTOR].total_production - calculate_water_consumption();
    double oxygen_rate = g_base.structures[STRUCTURE_OXYGEN_GENERATOR].total_production;
    double minerals_rate = g_base.structures[STRUCTURE_MINING_RIG].total_production;
    double food_rate = g_base.structures[STRUCTURE_GREENHOUSE].total_production;
    
    for (const auto& [session_id, info] : g_sessions) {
        if (!info.connection) continue;
        
        // Send DATA_UPDATE for resource values
        auto msg1 = binary::build_data_update_float64(1, g_base.resources.energy);
        info.connection->send_binary(msg1);
        auto msg2 = binary::build_data_update_float64(3, g_base.resources.water);
        info.connection->send_binary(msg2);
        auto msg3 = binary::build_data_update_float64(5, g_base.resources.oxygen);
        info.connection->send_binary(msg3);
        auto msg4 = binary::build_data_update_float64(7, g_base.resources.minerals);
        info.connection->send_binary(msg4);
        auto msg5 = binary::build_data_update_float64(9, g_base.resources.food);
        info.connection->send_binary(msg5);
        auto msg6 = binary::build_data_update_float64(11, (double)g_base.population);
        info.connection->send_binary(msg6);
        
        // Send DATA_UPDATE for rates
        auto msg7 = binary::build_data_update_float64(2, energy_rate);
        info.connection->send_binary(msg7);
        auto msg8 = binary::build_data_update_float64(4, water_rate);
        info.connection->send_binary(msg8);
        auto msg9 = binary::build_data_update_float64(6, oxygen_rate);
        info.connection->send_binary(msg9);
        auto msg10 = binary::build_data_update_float64(8, minerals_rate);
        info.connection->send_binary(msg10);
        auto msg11 = binary::build_data_update_float64(10, food_rate);
        info.connection->send_binary(msg11);
    }
}

static void broadcast_structure_built(StructureType type, uint32_t grid_x, uint32_t grid_y,
                                      const std::string& player_nick) {
    std::shared_lock sessions_lock(g_sessions_mutex);
    std::shared_lock base_lock(g_base_mutex);
    
    for (const auto& [session_id, info] : g_sessions) {
        if (!info.connection) continue;
        
        // Update minerals display
        auto msg = binary::build_data_update_float64(7, g_base.resources.minerals);
        info.connection->send_binary(msg);
        
        // Update grid cell - send LOAD_COMPONENT with updated text
        std::string cell_id = "cell-" + std::to_string(grid_y) + "-" + std::to_string(grid_x);
        std::string bg_color = "#0f3460";  // Built structure color
        ui::elements::div(cell_id)
            .parent("base-grid")
            .text(STRUCTURE_ICONS[type])
            .style("width: 40px; height: 40px; background: " + bg_color + 
                   "; border-radius: 4px; display: flex; align-items: center; justify-content: center; font-size: 18px;")
            .send(info.connection);
        
        // Add event log entry
        std::string message = player_nick + " built " + STRUCTURE_NAMES[type];
        std::string entry_id = "event-" + std::to_string(current_timestamp());
        ui::elements::div(entry_id)
            .parent("event-log")
            .text("[" + format_time(current_timestamp()) + "] " + message)
            .style(STYLE_EVENT_ENTRY)
            .send(info.connection);
    }
}

// =============================================================================
// Action Handlers
// =============================================================================

static bool try_build_structure(app_context_t* ctx, mars_state* s, StructureType type) {
    if (type >= STRUCTURE_COUNT) return false;
    
    // Check if we have space on grid
    uint32_t grid_x, grid_y;
    {
        std::shared_lock lock(g_base_mutex);
        grid_x = g_base.next_grid_x;
        grid_y = g_base.next_grid_y;
        
        if (grid_y >= GRID_HEIGHT) {
            return false;  // Grid full
        }
    }
    
    // Check and deduct resources
    {
        std::unique_lock lock(g_base_mutex);
        
        if (g_base.resources.minerals < STRUCTURE_COSTS[type]) {
            return false;  // Not enough minerals
        }
        
        g_base.resources.minerals -= STRUCTURE_COSTS[type];
        g_base.structures[type].count++;
        g_base.grid[grid_y][grid_x] = type;
        
        // Update next grid position
        g_base.next_grid_x++;
        if (g_base.next_grid_x >= GRID_WIDTH) {
            g_base.next_grid_x = 0;
            g_base.next_grid_y++;
        }
        
        recalculate_production();
    }
    
    // Update player contributions
    {
        std::unique_lock lock(g_contributions_mutex);
        g_contributions[s->session_id].structures_built++;
        g_contributions[s->session_id].minerals_contributed += STRUCTURE_COSTS[type];
    }
    
    // Broadcast update
    broadcast_structure_built(type, grid_x, grid_y, s->nick);
    
    std::cout << "[mars_base] " << s->nick << " built " << STRUCTURE_NAMES[type] << std::endl;
    return true;
}

// =============================================================================
// C API Implementation
// =============================================================================

extern "C" {

const char* app_get_name() {
    return "mars_base";
}

uint32_t app_get_api_version() {
    return (APP_API_VERSION_MAJOR << 16) | APP_API_VERSION_MINOR;
}

app_state_t app_create_state() {
    initialize_base();
    return new mars_state();
}

void app_destroy_state(app_state_t state) {
    auto* s = static_cast<mars_state*>(state);
    
    if (!s) return;
    
    std::string session_id = s->session_id;
    
    // Remove from sessions
    {
        std::unique_lock lock(g_sessions_mutex);
        g_sessions.erase(session_id);
    }
    
    delete s;
    std::cout << "[mars_base] Session destroyed: " << session_id << std::endl;
}

void app_init_ui(app_context_t* ctx, app_state_t state) {
    auto* s = static_cast<mars_state*>(state);
    
    // Save session info
    s->session_id = ctx->session_id;
    s->nick = "Player" + std::to_string(rand() % 10000);
    s->initialized = true;
    
    // Register session - extract connection from ctx (don't store ctx pointer!)
    auto connection = app::get_connection(ctx);
    {
        std::unique_lock sessions_lock(g_sessions_mutex);
        g_sessions[s->session_id] = SessionInfo{s, connection};
    }
    
    // Register contribution
    {
        std::unique_lock contributions_lock(g_contributions_mutex);
        g_contributions[s->session_id] = PlayerStats{s->nick, 0, 0.0, current_timestamp()};
    }
    
    // Start tick thread if not running
    start_tick_thread();
    
    // Main container
    app::send_element(ctx, ui::elements::div("main-container")
        .parent("app")
        .style(STYLE_CONTAINER));
    
    // Initialize UI components
    init_header(ctx);
    init_resource_dashboard(ctx);
    init_build_panel(ctx);
    init_base_grid(ctx);
    init_event_log(ctx);
    init_player_list(ctx);
    init_active_event_banner(ctx);
    
    std::cout << "[mars_base] UI initialized for session: " << s->session_id << std::endl;
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                       uint32_t numeric_id,
                       uint8_t action,
                       const char* data) {
    auto* s = static_cast<mars_state*>(state);
    
    if (!s) return;
    
    // Handle click events
    if (action == APP_ACTION_CLICK) {
        // Build button clicks: numeric_id = 20 + structure_type
        if (numeric_id >= CID_BUILD_BTN_BASE && numeric_id < CID_BUILD_BTN_BASE + STRUCTURE_COUNT) {
            int structure_type = numeric_id - CID_BUILD_BTN_BASE;
            try_build_structure(ctx, s, static_cast<StructureType>(structure_type));
        }
    }
}

} // extern "C"