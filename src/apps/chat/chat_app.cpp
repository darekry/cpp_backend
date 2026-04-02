// src/apps/chat/chat_app.cpp
// Chat application with multiple rooms
// Built into apps/chat.so

#include "../../app/app_api.h"
#include "../../app/app_helpers.hpp"
#include "../../binary/message_builders.hpp"
#include <iostream>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include <chrono>
#include <algorithm>
#include <shared_mutex>  // For thread-safety (API 1.2)
#include <atomic>        // For std::atomic

using namespace streaming;

// =============================================================================
// Constants
// =============================================================================

constexpr size_t MAX_HISTORY_SIZE = 50;
constexpr size_t MAX_INPUT_LENGTH = 256;

// Component IDs for fast routing (API v1.5)
enum ComponentId : uint32_t {
    CID_NICK_INPUT = 1,      // Login view - nick input
    CID_JOIN_BTN = 2,        // Login view - join button
    CID_LOGOUT_BTN = 3,      // Rooms view - logout button
    CID_MESSAGE_INPUT = 4,   // Chat view - message input
    CID_SEND_BTN = 5,        // Chat view - send button
    CID_LEAVE_BTN = 6,       // Chat view - leave button
    CID_MAIN_CONTAINER = 7,  // Main container (for REMOVE_COMPONENT)
    // Room join buttons use base + room index (100-199)
    CID_ROOM_JOIN_BASE = 100
};

// CSS Styles
constexpr const char* STYLE_CONTAINER = "max-width: 800px; margin: 0 auto; padding: 20px; font-family: Arial, sans-serif;";
constexpr const char* STYLE_HEADER = "display: flex; justify-content: space-between; align-items: center; padding: 10px 0; border-bottom: 1px solid #eee;";
constexpr const char* STYLE_BUTTON = "padding: 10px 20px; font-size: 14px; background: #007bff; color: white; border: none; border-radius: 4px; cursor: pointer;";
constexpr const char* STYLE_BUTTON_SECONDARY = "padding: 8px 16px; font-size: 12px; background: #6c757d; color: white; border: none; border-radius: 4px; cursor: pointer;";
constexpr const char* STYLE_INPUT = "padding: 10px; font-size: 14px; border: 1px solid #ccc; border-radius: 4px; width: 100%; box-sizing: border-box;";
constexpr const char* STYLE_MESSAGE = "padding: 8px 12px; margin: 4px 0; background: #f5f5f5; border-radius: 4px;";
constexpr const char* STYLE_MESSAGE_SYSTEM = "padding: 8px 12px; margin: 4px 0; background: #fff3cd; border-radius: 4px; color: #856404;";
constexpr const char* STYLE_ROOM_ITEM = "display: flex; justify-content: space-between; align-items: center; padding: 12px; margin: 8px 0; background: #f8f9fa; border-radius: 4px; border: 1px solid #dee2e6;";
constexpr const char* STYLE_MESSAGES_CONTAINER = "height: 300px; overflow-y: auto; border: 1px solid #dee2e6; border-radius: 4px; padding: 10px; background: white;";

// =============================================================================
// Forward Declarations
// =============================================================================

struct chat_state;

static void init_login_view(app_context_t* ctx, chat_state* s);
static void init_rooms_view(app_context_t* ctx, chat_state* s);
static void init_chat_view(app_context_t* ctx, chat_state* s);
static void handle_set_nick(app_context_t* ctx, chat_state* s, const std::string& nick);
static void handle_join_room(app_context_t* ctx, chat_state* s, const std::string& room_id);
static void handle_send_message(app_context_t* ctx, chat_state* s, const std::string& message);
static void handle_leave_room(app_context_t* ctx, chat_state* s);
static void handle_logout(app_context_t* ctx, chat_state* s);

// =============================================================================
// Data Structures
// =============================================================================

enum class View : uint8_t {
    LOGIN,      // Ekran logowania
    ROOMS,      // Lista pokoi
    CHAT        // Pokój czatu
};

// Wiadomość w historii
struct Message {
    std::string nick;
    std::string content;
    uint64_t timestamp;
    bool is_system;  // true dla wiadomości systemowych (dołączył/wyszedł)
};

// Użytkownik w pokoju
struct RoomUser {
    std::string nick;
    std::string session_id;
    app_context_t* ctx;
};

// Pokój
struct Room {
    std::string id;
    std::string name;
    std::string description;
    std::vector<Message> history;
    std::vector<RoomUser> users;
};

// Stan per-sesja
struct chat_state {
    std::string session_id;
    std::string nick;
    std::string current_room;
    std::string pending_input;  // Input buffer
    View current_view = View::LOGIN;
};

// Info o sesji dla globalnego rejestru
struct SessionInfo {
    chat_state* state;
    app_context_t* ctx;
};

// =============================================================================
// Global State (Thread-Safe for API 1.2)
// =============================================================================

static std::map<std::string, Room> g_rooms;
static std::map<std::string, SessionInfo> g_sessions;
static std::atomic<bool> g_initialized{false};  // Thread-safe initialization flag

// Mutexes for thread-safety
static std::shared_mutex g_rooms_mutex;
static std::shared_mutex g_sessions_mutex;

// Predefiniowane pokoje
static const struct {
    const char* id;
    const char* name;
    const char* description;
} DEFAULT_ROOMS[] = {
    {"general", "General", "Ogólne rozmowy"},
    {"random",  "Random",  "Losowe tematy"},
    {"tech",    "Tech",    "Technologie i programowanie"},
    {"gaming",  "Gaming",  "Gry i konsolki"},
    {"music",   "Music",   "Muzyka i koncerty"}
};

// =============================================================================
// Helper Functions
// =============================================================================

static uint64_t current_timestamp() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

static void initialize_rooms() {
    // Check if already initialized (quick check without lock)
    if (g_initialized) return;
    
    // Use write lock for initialization
    std::unique_lock lock(g_rooms_mutex);
    
    // Double-check after acquiring lock
    if (g_initialized) return;
    
    for (const auto& room_def : DEFAULT_ROOMS) {
        Room room;
        room.id = room_def.id;
        room.name = room_def.name;
        room.description = room_def.description;
        g_rooms[room_def.id] = std::move(room);
    }
    g_initialized = true;
    std::cout << "[chat_app] Initialized " << g_rooms.size() << " rooms" << std::endl;
}

// Remove component by numeric_id (v1.5)
static void remove_component(app_context_t* ctx, uint32_t numeric_id) {
    auto msg = binary::build_remove_component(numeric_id);
    app::send_binary(ctx, msg);  // Transparent TLS/non-TLS
}

static std::string format_time(uint64_t timestamp) {
    time_t time = timestamp / 1000;
    struct tm* tm_info = localtime(&time);
    char buffer[16];
    strftime(buffer, sizeof(buffer), "%H:%M", tm_info);
    return std::string(buffer);
}

// =============================================================================
// Synchronization Functions
// =============================================================================

static void send_message_to_ctx(app_context_t* ctx, const Message& msg, 
                                const std::string& parent_id, bool is_own) {
    // Format message text
    std::string time_str = format_time(msg.timestamp);
    std::string text;
    
    if (msg.is_system) {
        text = "[" + time_str + "] " + msg.content;
    } else {
        text = "[" + time_str + "] " + msg.nick + ": " + msg.content;
    }
    
    // Create unique ID for message
    std::string msg_id = "msg-" + std::to_string(msg.timestamp) + "-" + msg.nick;
    
    // Style based on message type
    std::string style = msg.is_system ? STYLE_MESSAGE_SYSTEM : 
                        (is_own ? "padding: 8px 12px; margin: 4px 0; background: #007bff; color: white; border-radius: 4px; margin-left: auto;" 
                                : STYLE_MESSAGE);
    
    app::send_element(ctx, ui::elements::div(msg_id)
        .parent(parent_id)
        .text(text)
        .style(style));
}

static void broadcast_to_room(const std::string& room_id, const Message& msg,
                             const std::string& exclude_session = "") {
    std::shared_lock lock(g_rooms_mutex);  // read lock
    auto it = g_rooms.find(room_id);
    if (it == g_rooms.end()) return;
    
    for (const auto& user : it->second.users) {
        if (user.session_id == exclude_session) continue;
        
        send_message_to_ctx(user.ctx, msg, "messages-list", false);
    }
}

static void add_message(const std::string& room_id, const std::string& nick,
                       const std::string& content, const std::string& session_id,
                       bool is_system = false) {
    Message msg{nick, content, current_timestamp(), is_system};
    
    {
        std::unique_lock lock(g_rooms_mutex);  // write lock
        auto& room = g_rooms[room_id];
        room.history.push_back(msg);
        
        // Limit history
        if (room.history.size() > MAX_HISTORY_SIZE) {
            room.history.erase(room.history.begin());
        }
    }
    
    // Broadcast to all users in room (uses its own read lock)
    broadcast_to_room(room_id, msg, session_id);
}

static void remove_user_from_room(const std::string& room_id, const std::string& session_id) {
    std::unique_lock lock(g_rooms_mutex);  // write lock
    auto it = g_rooms.find(room_id);
    if (it == g_rooms.end()) return;
    
    // Find user to get nick before removal
    std::string nick;
    for (const auto& user : it->second.users) {
        if (user.session_id == session_id) {
            nick = user.nick;
            break;
        }
    }
    
    // Remove from room
    auto& users = it->second.users;
    users.erase(
        std::remove_if(users.begin(), users.end(),
            [&session_id](const RoomUser& u) { return u.session_id == session_id; }),
        users.end()
    );
    
    // Release lock before broadcast to avoid deadlock
    lock.unlock();
    
    // Broadcast departure
    if (!nick.empty()) {
        add_message(room_id, "", nick + " wyszedł z pokoju", session_id, true);
    }
}

static void add_user_to_room(const std::string& room_id, const std::string& nick,
                            const std::string& session_id, app_context_t* ctx) {
    {
        std::unique_lock lock(g_rooms_mutex);  // write lock
        auto it = g_rooms.find(room_id);
        if (it == g_rooms.end()) return;
        
        // Add user to room
        it->second.users.push_back({nick, session_id, ctx});
    }
    
    // Broadcast arrival (uses its own lock)
    add_message(room_id, "", nick + " dołączył do pokoju", session_id, true);
}

// =============================================================================
// View: LOGIN
// =============================================================================

static void init_login_view(app_context_t* ctx, chat_state* s) {
    (void)s;  // Unused in login view
    
    // Container
    app::send_element(ctx, ui::elements::div("main-container")
        .parent("app")
        .style(STYLE_CONTAINER));
    
    // Login container
    app::send_element(ctx, ui::elements::div("login-container")
        .parent("main-container")
        .style("text-align: center; padding: 40px 0;"));
    
    // Title
    app::send_element(ctx, ui::elements::h1("login-title")
        .parent("login-container")
        .text("Chat App")
        .style("margin-bottom: 30px; color: #333;"));
    
    // Nick label
    app::send_element(ctx, ui::elements::p("nick-label")
        .parent("login-container")
        .text("Wybierz swój nick:")
        .style("margin: 10px 0; color: #666;"));
    
    // Nick input
    app::send_element(ctx, ui::elements::input("nick-input")
        .parent("login-container")
        .attr("type", "text")
        .attr("placeholder", "Wpisz nick...")
        .style("padding: 12px; font-size: 16px; border: 2px solid #007bff; border-radius: 4px; width: 300px; text-align: center;")
        .numeric_id(CID_NICK_INPUT)
        .on("input")
        .on("keydown"));
    
    // Join button
    app::send_element(ctx, ui::elements::button("join-btn")
        .parent("login-container")
        .text("Dołącz do czatu")
        .style(std::string(STYLE_BUTTON) + "margin-top: 20px; font-size: 16px; padding: 12px 30px;")
        .numeric_id(CID_JOIN_BTN)
        .on("click"));
    
    std::cout << "[chat_app] Login view initialized" << std::endl;
}

static void handle_set_nick(app_context_t* ctx, chat_state* s, const std::string& nick) {
    // Validate nick
    std::string trimmed = nick;
    // Trim whitespace
    size_t start = trimmed.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) {
        trimmed = "";
    } else {
        size_t end = trimmed.find_last_not_of(" \t\n\r");
        trimmed = trimmed.substr(start, end - start + 1);
    }
    
    if (trimmed.empty()) {
        std::cout << "[chat_app] Empty nick rejected" << std::endl;
        return;
    }
    
    // Check if nick is already taken (read lock)
    {
        std::shared_lock lock(g_sessions_mutex);  // read lock
        for (const auto& [sid, info] : g_sessions) {
            if (info.state->nick == trimmed && sid != s->session_id) {
                std::cout << "[chat_app] Nick '" << trimmed << "' already taken" << std::endl;
                // Could show error message to user
                return;
            }
        }
    }
    
    s->nick = trimmed;
    s->current_view = View::ROOMS;
    
    // Update session info (write lock)
    {
        std::unique_lock lock(g_sessions_mutex);  // write lock
        g_sessions[s->session_id].state = s;
    }
    
    // Switch to rooms view
    remove_component(ctx, CID_MAIN_CONTAINER);
    init_rooms_view(ctx, s);
    
    std::cout << "[chat_app] User set nick: " << trimmed << std::endl;
}

// =============================================================================
// View: ROOMS
// =============================================================================

static void init_rooms_view(app_context_t* ctx, chat_state* s) {
    // Container
    app::send_element(ctx, ui::elements::div("main-container")
        .parent("app")
        .style(STYLE_CONTAINER));
    
    // Header bar
    app::send_element(ctx, ui::elements::div("header-bar")
        .parent("main-container")
        .style(STYLE_HEADER));
    
    // User info
    app::send_element(ctx, ui::elements::span("user-nick")
        .parent("header-bar")
        .text("Witaj, " + s->nick + "!")
        .style("font-weight: bold;"));
    
    // Logout button
    app::send_element(ctx, ui::elements::button("logout-btn")
        .parent("header-bar")
        .text("Wyloguj")
        .style(STYLE_BUTTON_SECONDARY)
        .numeric_id(CID_LOGOUT_BTN)
        .on("click"));
    
    // Title
    app::send_element(ctx, ui::elements::h2("rooms-title")
        .parent("main-container")
        .text("Pokoje")
        .style("margin: 20px 0 10px 0;"));
    
    // Rooms list
    app::send_element(ctx, ui::elements::div("rooms-list")
        .parent("main-container")
        .style("margin-bottom: 20px;"));
    
    // Add rooms (read lock)
    {
        std::shared_lock lock(g_rooms_mutex);  // read lock
        for (const auto& [room_id, room] : g_rooms) {
            std::string room_item_id = "room-item-" + room_id;
            std::string room_name_id = "room-name-" + room_id;
            std::string room_count_id = "room-count-" + room_id;
            std::string room_desc_id = "room-desc-" + room_id;
            std::string join_btn_id = "room-join-btn-" + room_id;
            
            // Room item container
            app::send_element(ctx, ui::elements::div(room_item_id)
                .parent("rooms-list")
                .style(STYLE_ROOM_ITEM));
            
            // Room info (left side)
            app::send_element(ctx, ui::elements::div(room_name_id + "-container")
                .parent(room_item_id)
                .style("flex: 1;"));
            
            // Room name and count
            std::string name_text = room.name + " (" + std::to_string(room.users.size()) + ")";
            app::send_element(ctx, ui::elements::span(room_name_id)
                .parent(room_name_id + "-container")
                .text(name_text)
                .style("font-weight: bold;"));
            
            // Room description
            app::send_element(ctx, ui::elements::div(room_desc_id)
                .parent(room_name_id + "-container")
                .text(room.description)
                .style("font-size: 12px; color: #666; margin-top: 4px;"));
            
            // Join button - numeric_id = CID_ROOM_JOIN_BASE + room_index
            uint32_t room_numeric_id = CID_ROOM_JOIN_BASE + static_cast<uint32_t>(std::distance(g_rooms.begin(), g_rooms.find(room_id)));
            app::send_element(ctx, ui::elements::button(join_btn_id)
                .parent(room_item_id)
                .text("Dołącz")
                .style(STYLE_BUTTON)
                .numeric_id(room_numeric_id)
                .on("click"));
        }
    }
    
    // Users online section (read lock)
    std::string online_users = "Online: ";
    bool first = true;
    {
        std::shared_lock lock(g_sessions_mutex);  // read lock
        for (const auto& [sid, info] : g_sessions) {
            if (!info.state->nick.empty()) {
                if (!first) online_users += ", ";
                online_users += info.state->nick;
                first = false;
            }
        }
    }
    if (first) online_users += "brak";
    
    app::send_element(ctx, ui::elements::div("users-online")
        .parent("main-container")
        .text(online_users)
        .style("color: #666; font-size: 14px;"));
    
    std::cout << "[chat_app] Rooms view initialized" << std::endl;
}

static void handle_join_room(app_context_t* ctx, chat_state* s, const std::string& room_id) {
    // Check if room exists (read lock)
    {
        std::shared_lock lock(g_rooms_mutex);  // read lock
        if (g_rooms.find(room_id) == g_rooms.end()) {
            std::cout << "[chat_app] Room not found: " << room_id << std::endl;
            return;
        }
    }
    
    s->current_room = room_id;
    s->current_view = View::CHAT;
    
    // Add user to room (uses its own lock)
    add_user_to_room(room_id, s->nick, s->session_id, ctx);
    
    // Switch to chat view
    remove_component(ctx, CID_MAIN_CONTAINER);
    init_chat_view(ctx, s);
    
    std::cout << "[chat_app] User joined room: " << room_id << std::endl;
}

static void handle_logout(app_context_t* ctx, chat_state* s) {
    // Clear user state
    s->nick = "";
    s->current_room = "";
    s->current_view = View::LOGIN;
    
    // Switch to login view
    remove_component(ctx, CID_MAIN_CONTAINER);
    init_login_view(ctx, s);
    
    std::cout << "[chat_app] User logged out" << std::endl;
}

// =============================================================================
// View: CHAT
// =============================================================================

static void init_chat_view(app_context_t* ctx, chat_state* s) {
    // Get room info (read lock)
    std::string room_name;
    std::vector<Message> history;
    std::vector<std::string> room_users;
    {
        std::shared_lock lock(g_rooms_mutex);  // read lock
        auto& room = g_rooms[s->current_room];
        room_name = room.name;
        history = room.history;
        for (const auto& user : room.users) {
            room_users.push_back(user.nick);
        }
    }
    
    // Container
    app::send_element(ctx, ui::elements::div("main-container")
        .parent("app")
        .style(STYLE_CONTAINER));
    
    // Header bar
    app::send_element(ctx, ui::elements::div("header-bar")
        .parent("main-container")
        .style(STYLE_HEADER));
    
    // Room title
    app::send_element(ctx, ui::elements::h2("room-title")
        .parent("header-bar")
        .text(room_name)
        .style("margin: 0;"));
    
    // Leave button
    app::send_element(ctx, ui::elements::button("leave-btn")
        .parent("header-bar")
        .text("Wyjdź")
        .style(STYLE_BUTTON_SECONDARY)
        .numeric_id(CID_LEAVE_BTN)
        .on("click"));
    
    // Chat container
    app::send_element(ctx, ui::elements::div("chat-container")
        .parent("main-container")
        .style("margin-top: 20px;"));
    
    // Messages container with scroll
    app::send_element(ctx, ui::elements::div("messages-container")
        .parent("chat-container")
        .style(STYLE_MESSAGES_CONTAINER));
    
    // Messages list
    app::send_element(ctx, ui::elements::div("messages-list")
        .parent("messages-container")
        .style("display: flex; flex-direction: column;"));
    
    // Show history
    for (const auto& msg : history) {
        bool is_own = (msg.nick == s->nick && !msg.is_system);
        send_message_to_ctx(ctx, msg, "messages-list", is_own);
    }
    
    // Users in room
    std::string users_text = "Użytkownicy: ";
    bool first = true;
    for (const auto& nick : room_users) {
        if (!first) users_text += ", ";
        users_text += nick;
        first = false;
    }
    
    app::send_element(ctx, ui::elements::div("users-in-room")
        .parent("chat-container")
        .text(users_text)
        .style("margin-top: 10px; padding: 8px; background: #f8f9fa; border-radius: 4px; font-size: 12px; color: #666;"));
    
    // Input container
    app::send_element(ctx, ui::elements::div("input-container")
        .parent("chat-container")
        .style("display: flex; gap: 10px; margin-top: 10px;"));
    
    // Message input
    app::send_element(ctx, ui::elements::input("message-input")
        .parent("input-container")
        .attr("type", "text")
        .attr("placeholder", "Napisz wiadomość...")
        .style("flex: 1; " + std::string(STYLE_INPUT))
        .numeric_id(CID_MESSAGE_INPUT)
        .on("input")
        .on("keydown"));
    
    // Send button
    app::send_element(ctx, ui::elements::button("send-btn")
        .parent("input-container")
        .text("Wyślij")
        .style(STYLE_BUTTON)
        .numeric_id(CID_SEND_BTN)
        .on("click"));
    
    std::cout << "[chat_app] Chat view initialized for room: " << s->current_room << std::endl;
}

static void handle_send_message(app_context_t* ctx, chat_state* s, const std::string& message) {
    if (message.empty() || s->current_room.empty()) return;
    
    // Truncate if too long
    std::string content = message;
    if (content.length() > MAX_INPUT_LENGTH) {
        content = content.substr(0, MAX_INPUT_LENGTH);
    }
    
    // Add message to history and broadcast (uses its own lock)
    Message msg{s->nick, content, current_timestamp(), false};
    
    {
        std::unique_lock lock(g_rooms_mutex);  // write lock
        auto& room = g_rooms[s->current_room];
        room.history.push_back(msg);
        
        // Limit history
        if (room.history.size() > MAX_HISTORY_SIZE) {
            room.history.erase(room.history.begin());
        }
    }
    
    // Broadcast to others (uses its own read lock)
    broadcast_to_room(s->current_room, msg, s->session_id);
    
    // Add own message to UI
    send_message_to_ctx(ctx, msg, "messages-list", true);
    
    // Clear input buffer
    s->pending_input = "";
    
    // Clear input field via update
    app::update_text(ctx, CID_MESSAGE_INPUT, "");
    
    std::cout << "[chat_app] Message sent in room " << s->current_room << ": " << content << std::endl;
}

static void handle_leave_room(app_context_t* ctx, chat_state* s) {
    if (s->current_room.empty()) return;
    
    // Remove user from room
    remove_user_from_room(s->current_room, s->session_id);
    
    std::string old_room = s->current_room;
    s->current_room = "";
    s->current_view = View::ROOMS;
    
    // Switch to rooms view
    remove_component(ctx, CID_MAIN_CONTAINER);
    init_rooms_view(ctx, s);
    
    std::cout << "[chat_app] User left room: " << old_room << std::endl;
}

// =============================================================================
// C API Implementation
// =============================================================================

extern "C" {

const char* app_get_name() {
    return "chat";
}

uint32_t app_get_api_version() {
    return (APP_API_VERSION_MAJOR << 16) | APP_API_VERSION_MINOR;
}

app_state_t app_create_state() {
    // Initialize rooms on first call
    initialize_rooms();
    
    return new chat_state();
}

void app_destroy_state(app_state_t state) {
    auto* s = static_cast<chat_state*>(state);
    
    if (!s) return;
    
    // Save session_id for logging before delete
    std::string session_id = s->session_id;
    
    // Remove from room if in one (uses its own lock)
    if (!s->current_room.empty()) {
        remove_user_from_room(s->current_room, s->session_id);
    }
    
    // Remove from global sessions (write lock)
    {
        std::unique_lock lock(g_sessions_mutex);  // write lock
        g_sessions.erase(s->session_id);
    }
    
    delete s;
    std::cout << "[chat_app] State destroyed for session: " << session_id << std::endl;
}

void app_init_ui(app_context_t* ctx, app_state_t state) {
    auto* s = static_cast<chat_state*>(state);
    
    // Save session_id in state
    s->session_id = ctx->session_id;
    
    // Register in global sessions (write lock)
    {
        std::unique_lock lock(g_sessions_mutex);  // write lock
        g_sessions[s->session_id] = SessionInfo{s, ctx};
    }
    
    // Initialize login view
    init_login_view(ctx, s);
    
    std::cout << "[chat_app] UI initialized for session: " << s->session_id << std::endl;
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                      uint32_t numeric_id,
                      uint8_t action, const char* data) {
    auto* s = static_cast<chat_state*>(state);
    
    if (!s) return;
    
    // Handle input events - store value in state
    if (action == APP_ACTION_INPUT) {
        // Extract value from binary data using helper function
        std::string value = app::get_action_string(data, "value", "");
        
        // Store based on numeric_id
        if (numeric_id == CID_NICK_INPUT || numeric_id == CID_MESSAGE_INPUT) {
            s->pending_input = value;
        }
        return;
    }
    
    // Handle keydown events
    if (action == APP_ACTION_KEYDOWN) {
        // Check for Enter key using helper function
        std::string key = app::get_action_string(data, "key", "");
        bool is_enter = (key == "Enter");
        
        if (is_enter) {
            if (s->current_view == View::LOGIN && numeric_id == CID_NICK_INPUT) {
                handle_set_nick(ctx, s, s->pending_input);
                return;
            }
            if (s->current_view == View::CHAT && numeric_id == CID_MESSAGE_INPUT) {
                handle_send_message(ctx, s, s->pending_input);
                return;
            }
        }
        return;
    }
    
    // Handle click events based on numeric_id
    if (action == APP_ACTION_CLICK) {
        // LOGIN view
        if (s->current_view == View::LOGIN) {
            if (numeric_id == CID_JOIN_BTN) {
                handle_set_nick(ctx, s, s->pending_input);
            }
            return;
        }
        
        // ROOMS view
        if (s->current_view == View::ROOMS) {
            if (numeric_id == CID_LOGOUT_BTN) {
                handle_logout(ctx, s);
            }
            else if (numeric_id >= CID_ROOM_JOIN_BASE && numeric_id < CID_ROOM_JOIN_BASE + 100) {
                // Room join button - extract room index
                uint32_t room_index = numeric_id - CID_ROOM_JOIN_BASE;
                // Get room_id from index
                std::shared_lock lock(g_rooms_mutex);
                if (room_index < g_rooms.size()) {
                    auto it = g_rooms.begin();
                    std::advance(it, room_index);
                    std::string room_id = it->first;
                    lock.unlock();
                    handle_join_room(ctx, s, room_id);
                }
            }
            return;
        }
        
        // CHAT view
        if (s->current_view == View::CHAT) {
            if (numeric_id == CID_SEND_BTN) {
                handle_send_message(ctx, s, s->pending_input);
            }
            else if (numeric_id == CID_LEAVE_BTN) {
                handle_leave_room(ctx, s);
            }
            return;
        }
    }
}

} // extern "C"