#ifndef STREAMING_APP_API_H
#define STREAMING_APP_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Forward declarations (opaque pointers)
struct app_context;
typedef struct app_context app_context_t;

// App state is opaque to the server - app manages its own state
typedef void* app_state_t;

// Action codes for USER_ACTION (zgodnie z binary-protocol.md)
typedef enum {
    APP_ACTION_CLICK  = 0x01,
    APP_ACTION_INPUT  = 0x02,
    APP_ACTION_CHANGE = 0x03,
    APP_ACTION_FOCUS  = 0x04,
    APP_ACTION_BLUR   = 0x05,
    APP_ACTION_SUBMIT = 0x06,
    APP_ACTION_KEYDOWN = 0x07,
    APP_ACTION_KEYUP   = 0x08
} app_action_t;

// App context - passed to every app function
// Contains everything the app needs to interact with the server
struct app_context {
    // WebSocket connection for sending messages
    void* connection;  // std::shared_ptr<ws::connection>* or std::shared_ptr<ws::ssl_connection>* (opaque)
    
    // Session ID for logging/debugging
    const char* session_id;
    
    // TLS connection flag - true if connection is ssl_connection, false if connection
    bool is_tls_connection;
    
    // Reserved for future use
    void* reserved[3];
};

// Version info for ABI compatibility
#define APP_API_VERSION_MAJOR 1
#define APP_API_VERSION_MINOR 4  // Zmieniono z 1.2 na 1.4 (numeric_id in handle_action)

// Function table (vtable) - loaded via dlsym
typedef struct {
    const char* (*get_name)(void);
    uint32_t (*get_api_version)(void);
    app_state_t (*create_state)(void);
    void (*destroy_state)(app_state_t state);
    void (*init_ui)(app_context_t* ctx, app_state_t state);
    void (*handle_action)(app_context_t* ctx, app_state_t state,
                          const char* component_id,
                          uint32_t numeric_id,       // v1.4: numeric_id for fast routing (0 = not assigned)
                          uint8_t action,            // ActionCode jako uint8_t
                          const char* data);
} app_vtable_t;

// =============================================================================
// REQUIRED EXPORTED FUNCTIONS (C linkage, no name mangling)
// Each .so must implement these:
// =============================================================================

// Get app name (e.g., "counter", "echo")
extern const char* app_get_name(void);

// Get API version for compatibility check
extern uint32_t app_get_api_version(void);

// Create new state instance (called once per session/connection)
extern app_state_t app_create_state(void);

// Destroy state instance (called on disconnect)
extern void app_destroy_state(app_state_t state);

// Initialize UI - send LOAD_COMPONENT messages
extern void app_init_ui(app_context_t* ctx, app_state_t state);

// Handle user action - process click, input, etc.
// numeric_id: v1.4 - numeric component ID for fast routing (0 = not assigned)
// action: app_action_t enum value (uint8_t)
// data: Binary-serialized ValueMap (use parse_action_data_binary() to parse)
//       Contains action-specific data (e.g., {"value": "text"} for input)
extern void app_handle_action(app_context_t* ctx, app_state_t state,
                              const char* component_id,
                              uint32_t numeric_id,
                              uint8_t action,
                              const char* data);

#ifdef __cplusplus
}
#endif

// =============================================================================
// C++ THREAD-SAFETY HELPERS (API version 1.2)
// Available when compiled with C++ - for applications with global state
// =============================================================================

#ifdef __cplusplus
#include <mutex>
#include <shared_mutex>

namespace streaming::app {

// RAII exclusive lock guard for global state
// Use for write operations on global state
// Example: global_state_lock lock; g_rooms[id] = room;
class global_state_lock {
public:
    global_state_lock() { get_mutex().lock(); }
    ~global_state_lock() { get_mutex().unlock(); }
    
    // Non-copyable, non-movable
    global_state_lock(const global_state_lock&) = delete;
    global_state_lock& operator=(const global_state_lock&) = delete;
    
    static std::mutex& get_mutex() {
        static std::mutex mutex;
        return mutex;
    }
};

// RAII shared lock guard for global state
// Use for read operations on global state
// Example: global_state_shared_lock lock; auto& room = g_rooms.at(id);
class global_state_shared_lock {
public:
    global_state_shared_lock() { get_mutex().lock_shared(); }
    ~global_state_shared_lock() { get_mutex().unlock_shared(); }
    
    // Non-copyable, non-movable
    global_state_shared_lock(const global_state_shared_lock&) = delete;
    global_state_shared_lock& operator=(const global_state_shared_lock&) = delete;
    
    static std::shared_mutex& get_mutex() {
        static std::shared_mutex mutex;
        return mutex;
    }
};

} // namespace streaming::app
#endif // __cplusplus

#endif // STREAMING_APP_API_H