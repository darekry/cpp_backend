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

// App context - passed to every app function
// Contains everything the app needs to interact with the server
struct app_context {
    // WebSocket connection for sending messages
    void* connection;  // std::shared_ptr<ws::connection>* (opaque)
    
    // Session ID for logging/debugging
    const char* session_id;
    
    // Reserved for future use
    void* reserved[4];
};

// Version info for ABI compatibility
#define APP_API_VERSION_MAJOR 1
#define APP_API_VERSION_MINOR 0

// Function table (vtable) - loaded via dlsym
typedef struct {
    const char* (*get_name)(void);
    uint32_t (*get_api_version)(void);
    app_state_t (*create_state)(void);
    void (*destroy_state)(app_state_t state);
    void (*init_ui)(app_context_t* ctx, app_state_t state);
    void (*handle_action)(app_context_t* ctx, app_state_t state,
                          const char* component_id,
                          const char* action,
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
extern void app_handle_action(app_context_t* ctx, app_state_t state,
                              const char* component_id,
                              const char* action,
                              const char* data);

#ifdef __cplusplus
}
#endif

#endif // STREAMING_APP_API_H