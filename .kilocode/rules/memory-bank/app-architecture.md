# App Architecture: Single .so Loading

## Wersja dokumentu: 1.1 (Uproszczona)
## Data: 2026-03-10

---

## 1. Overview

### 1.1 Cel
Architektura pozwala na:
- **Budowanie aplikacji jako osobne biblioteki .so** - możliwa rekompilacja samej aplikacji bez rekompilacji serwera
- **Ładowanie .so przez parametr CLI** - `./streaming_server --app ./my_app.so`
- **Domyślna aplikacja** - `./apps/default.so` jeśli nie podano parametru
- **Jedna aplikacja na cały serwer** - jeśli ktoś potrzebuje wielu "sub-aplikacji", implementuje wewnętrzny routing w swojej aplikacji

### 1.2 Kluczowe Decyzje

| Decyzja | Wybór | Uzasadnienie |
|---------|-------|--------------|
| Ilość aplikacji | **Tylko jedna** | Prostota - aplikacja może mieć wewnętrzny routing |
| Zarządzanie stanem | W serwerze (opaque pointer) | Spójność z obecną architekturą |
| Dostęp do API | Linkowanie z `-lstreaming` | Aplikacje mają dostęp do `ui::element`, `ws::connection` |
| Ścieżka ładowania | CLI argument lub `./apps/default.so` | Jawna konfiguracja |
| Interfejs aplikacji | C API | ABI compatibility między kompilatorami |

---

## 2. Diagram Architektury

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                         STREAMING SERVER (main.cpp)                         │
├─────────────────────────────────────────────────────────────────────────────┤
│                                                                             │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                         CLI PARSER                                   │   │
│  │  ./streaming_server                     # ./apps/default.so         │   │
│  │  ./streaming_server --app ./my_app.so   # custom path               │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                    │                                        │
│                                    ▼                                        │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                         APP LOADER (single load)                     │   │
│  │  - dlopen(path)                                                     │   │
│  │  - dlsym("app_get_name")                                            │   │
│  │  - dlsym("app_init_ui")                                             │   │
│  │  - dlsym("app_handle_action")                                       │   │
│  │  - store in global loaded_app                                       │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                    │                                        │
│                                    ▼                                        │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                      SINGLE LOADED APP                               │   │
│  │  ┌───────────────────────────────────────────────────────────────┐  │   │
│  │  │  loaded_app {                                                 │  │   │
│  │  │      void* handle;        // dlopen handle                    │  │   │
│  │  │      app_vtable vtable;    // function pointers               │  │   │
│  │  │  }                                                           │  │   │
│  │  └───────────────────────────────────────────────────────────────┘  │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                    │                                        │
│                                    ▼                                        │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                    SESSION STATE (per-connection)                    │   │
│  │  ┌───────────────────────────────────────────────────────────────┐  │   │
│  │  │  app_state_t state;    // opaque pointer (owned by app)       │  │   │
│  │  │  // Created by app_create_state() on connect                  │  │   │
│  │  │  // Destroyed by app_destroy_state() on disconnect            │  │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                                                             │
└─────────────────────────────────────────────────────────────────────────────┘
                                     │
                                     │ dlopen/dlsym
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│                      APPLICATION .so (my_app.so)                            │
├─────────────────────────────────────────────────────────────────────────────┤
│                                                                             │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                         C API (extern "C")                           │   │
│  │                                                                      │   │
│  │  const char* app_get_name();                                        │   │
│  │  app_state_t app_create_state();                                    │   │
│  │  void app_destroy_state(app_state_t state);                         │   │
│  │  void app_init_ui(app_context_t* ctx, app_state_t state);           │   │
│  │  void app_handle_action(app_context_t* ctx, app_state_t state,      │   │
│  │                         const char* component_id,                    │   │
│  │                         const char* action, const char* data);       │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                    │                                        │
│                                    ▼                                        │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                    LINKED WITH -lstreaming                           │   │
│  │  - ui::element (fluent API for building components)                 │   │
│  │  - ui::update (update_text, update_style, etc.)                     │   │
│  │  - ws::connection (send binary messages)                            │   │
│  │  - binary::BinaryWriter (build binary payloads)                     │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                                                             │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │              OPTIONAL: INTERNAL ROUTING (app responsibility)         │   │
│  │  // Jeśli aplikacja potrzebuje wielu "sub-aplikacji"                │   │
│  │  struct my_state {                                                  │   │
│  │      int current_view;  // 0 = counter, 1 = echo, 2 = settings     │   │
│  │      // ... view-specific state                                    │   │
│  │  };                                                                 │   │
│  │  void handle_action(...) {                                          │   │
│  │      switch (state->current_view) {                                 │   │
│  │          case 0: handle_counter_action(...); break;                 │   │
│  │          case 1: handle_echo_action(...); break;                    │   │
│  │      }                                                              │   │
│  │  }                                                                  │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                                                             │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## 3. C API Definition

### 3.1 Nagłówek aplikacji (`src/app/app_api.h`)

```cpp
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
```

### 3.2 Helper functions dla aplikacji C++

Aplikacje linkują z `-lstreaming` i mogą używać C++ API:

```cpp
// src/app/app_helpers.hpp
#pragma once

#include "app_api.h"
#include "../ws/connection.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include <memory>

namespace streaming {
namespace app {

// Helper to get connection from context
inline std::shared_ptr<ws::connection> get_connection(app_context_t* ctx) {
    return *static_cast<std::shared_ptr<ws::connection>*>(ctx->connection);
}

// Helper to send UI element
inline void send_element(app_context_t* ctx, ui::element&& elem) {
    auto conn = get_connection(ctx);
    elem.send(conn);
}

// Helper to update text
inline void update_text(app_context_t* ctx, const char* id, const char* text) {
    auto conn = get_connection(ctx);
    ui::update_text(conn, id, text);
}

} // namespace app
} // namespace streaming
```

---

## 4. App Loader (Simplified)

### 4.1 Nagłówek (`src/app/app_loader.hpp`)

```cpp
#pragma once

#include "app_api.h"
#include <string>
#include <memory>

namespace streaming {
namespace app {

// Loaded app info (SINGLE INSTANCE)
struct loaded_app {
    void* handle;           // dlopen handle
    app_vtable_t vtable;    // Function pointers
    std::string path;       // Path to .so file
    std::string name;       // App name from app_get_name()
};

// App loader - handles dlopen/dlsym for single app
class app_loader {
public:
    ~app_loader();
    
    // Load single .so file
    // Returns nullptr on failure (check last_error())
    std::unique_ptr<loaded_app> load(const std::string& path);
    
    // Get last error message
    const std::string& last_error() const { return last_error_; }
    
private:
    bool load_symbols(loaded_app* app);
    std::string last_error_;
};

} // namespace app
} // namespace streaming
```

### 4.2 Implementacja (`src/app/app_loader.cpp`)

```cpp
#include "app_loader.hpp"
#include <dlfcn.h>
#include <iostream>

namespace streaming {
namespace app {

app_loader::~app_loader() = default;

std::unique_ptr<loaded_app> app_loader::load(const std::string& path) {
    // Open shared library
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        last_error_ = "dlopen failed: " + std::string(dlerror());
        std::cerr << "[app_loader] " << last_error_ << std::endl;
        return nullptr;
    }
    
    auto app = std::make_unique<loaded_app>();
    app->handle = handle;
    app->path = path;
    
    if (!load_symbols(app.get())) {
        dlclose(handle);
        return nullptr;
    }
    
    // Get app name
    app->name = app->vtable.get_name();
    
    // Check API version
    uint32_t version = app->vtable.get_api_version();
    if ((version >> 16) != APP_API_VERSION_MAJOR) {
        last_error_ = "API version mismatch: expected " + 
                      std::to_string(APP_API_VERSION_MAJOR) + 
                      ", got " + std::to_string(version >> 16);
        std::cerr << "[app_loader] " << last_error_ << std::endl;
        dlclose(handle);
        return nullptr;
    }
    
    std::cout << "[app_loader] Loaded app '" << app->name 
              << "' from " << path << std::endl;
    
    return app;
}

bool app_loader::load_symbols(loaded_app* app) {
    #define LOAD_SYMBOL(name, type) \
        app->vtable.name = (type)dlsym(app->handle, "app_" #name); \
        if (!app->vtable.name) { \
            last_error_ = "Missing symbol: app_" #name; \
            std::cerr << "[app_loader] " << last_error_ << std::endl; \
            return false; \
        }
    
    LOAD_SYMBOL(get_name, const char* (*)(void));
    LOAD_SYMBOL(get_api_version, uint32_t (*)(void));
    LOAD_SYMBOL(create_state, app_state_t (*)(void));
    LOAD_SYMBOL(destroy_state, void (*)(app_state_t));
    LOAD_SYMBOL(init_ui, void (*)(app_context_t*, app_state_t));
    LOAD_SYMBOL(handle_action, void (*)(app_context_t*, app_state_t, 
                                         const char*, const char*, const char*));
    
    #undef LOAD_SYMBOL
    return true;
}

} // namespace app
} // namespace streaming
```

---

## 5. CLI Parameters

### 5.1 Parsing (`src/cli.hpp`)

```cpp
#pragma once

#include <string>

namespace streaming {
namespace cli {

struct options {
    std::string app_path = "./apps/default.so";  // Default app path
    int port = 8089;                               // WebSocket port
    bool show_help = false;
};

// Parse command line arguments
// Returns false if --help or error
bool parse(int argc, char* argv[], options& opts);

// Print usage
void print_usage(const char* program_name);

} // namespace cli
} // namespace streaming
```

### 5.2 Implementacja (`src/cli.cpp`)

```cpp
#include "cli.hpp"
#include <iostream>
#include <cstring>

namespace streaming {
namespace cli {

bool parse(int argc, char* argv[], options& opts) {
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            opts.show_help = true;
            return true;
        }
        else if (strcmp(arg, "--app") == 0 || strcmp(arg, "-a") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "Error: --app requires a path argument" << std::endl;
                return false;
            }
            opts.app_path = argv[++i];
        }
        else if (strcmp(arg, "--port") == 0 || strcmp(arg, "-p") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "Error: --port requires a number argument" << std::endl;
                return false;
            }
            opts.port = std::stoi(argv[++i]);
        }
        else {
            std::cerr << "Unknown argument: " << arg << std::endl;
            return false;
        }
    }
    return true;
}

void print_usage(const char* program_name) {
    std::cout << "Usage: " << program_name << " [OPTIONS]\n\n"
              << "Options:\n"
              << "  -a, --app <path>     Path to app .so (default: ./apps/default.so)\n"
              << "  -p, --port <number>  WebSocket port (default: 8089)\n"
              << "  -h, --help           Show this help\n\n"
              << "Examples:\n"
              << "  " << program_name << "\n"
              << "  " << program_name << " --app ./my_app.so\n"
              << "  " << program_name << " --port 9000 --app ./apps/counter.so\n";
}

} // namespace cli
} // namespace streaming
```

---

## 6. Directory Structure

### 6.1 Nowa struktura katalogów

```
cpp_backend/
├── apps/                          # Application .so files (built apps)
│   └── default.so                 # Default app (built from src/demo/)
│
├── src/
│   ├── main.cpp                   # Server entry point (updated)
│   ├── config.hpp                 # Configuration
│   │
│   ├── app/                       # NEW: App loading infrastructure
│   │   ├── app_api.h              # C API definition
│   │   ├── app_helpers.hpp        # C++ helper functions
│   │   ├── app_loader.hpp         # Loader class
│   │   ├── app_loader.cpp         # Loader implementation
│   │   ├── cli.hpp                # CLI parsing
│   │   └── cli.cpp                # CLI implementation
│   │
│   ├── demo/                      # KEEP: Built into default.so
│   │   ├── demo.hpp               # Demo interface
│   │   ├── demo.cpp               # Demo registry
│   │   ├── counter_demo.hpp       # Counter demo
│   │   ├── counter_demo.cpp       # Counter demo
│   │   ├── echo_demo.hpp          # Echo demo
│   │   └── echo_demo.cpp          # Echo demo
│   │
│   ├── ws/                        # WebSocket (unchanged)
│   ├── binary/                    # Binary protocol (unchanged)
│   ├── ui/                        # UI elements (unchanged)
│   └── generated/                 # Generated files (unchanged)
│
├── lib/                           # NEW: Shared library for apps
│   └── libstreaming.so            # Core functionality (ui, ws, binary)
│
├── Makefile                       # Updated for .so builds
└── README.md
```

---

## 7. main.cpp Integration

### 7.1 Updated main.cpp (simplified flow)

```cpp
#include "config.hpp"
#include "ws/server.hpp"
#include "app/app_loader.hpp"
#include "app/app_helpers.hpp"
#include "app/cli.hpp"
#include "generated/binary_client_js.hpp"

#include <iostream>
#include <memory>

using namespace streaming;

// Global loaded app (single instance)
static std::unique_ptr<app::loaded_app> g_app;

// Per-session state: session_id -> app_state_t
static std::unordered_map<std::string, app::app_state_t> session_states;
static std::unordered_map<std::string, bool> session_binary_ready;

// ... generate_session_id(), escape_json_string(), etc. ...

int main(int argc, char* argv[]) {
    // Parse CLI
    cli::options opts;
    if (!cli::parse(argc, argv, opts)) {
        return 1;
    }
    if (opts.show_help) {
        cli::print_usage(argv[0]);
        return 0;
    }
    
    try {
        std::cout << "Starting Streaming WebSocket Server..." << std::endl;
        std::cout << "Port: " << opts.port << std::endl;
        
        // Load single app
        app::app_loader loader;
        g_app = loader.load(opts.app_path);
        if (!g_app) {
            std::cerr << "Failed to load app: " << opts.app_path << std::endl;
            std::cerr << "Error: " << loader.last_error() << std::endl;
            return 1;
        }
        
        std::cout << "App: " << g_app->name << std::endl;
        
        asio::io_context io_context;
        auto ws_server_ptr = std::make_shared<ws::server>(io_context, opts.port);
        
        ws_server_ptr->set_connect_handler([](std::shared_ptr<ws::connection> conn) {
            auto session_id = generate_session_id();
            
            // Create app state via app's create_state()
            app::app_state_t app_state = g_app->vtable.create_state();
            session_states[session_id] = app_state;
            session_binary_ready[session_id] = false;
            
            // Binary handler
            conn->set_binary_handler([conn, session_id](std::shared_ptr<ws::connection>, 
                                                         const std::vector<uint8_t>& data) {
                auto state_it = session_states.find(session_id);
                if (state_it == session_states.end()) return;
                
                auto app_state = state_it->second;
                
                if (data.size() < 8) return;
                uint8_t msg_type = data[1];
                
                // BINARY_MODE_READY
                if (msg_type == static_cast<uint8_t>(MsgType::BINARY_MODE_READY)) {
                    session_binary_ready[session_id] = true;
                    
                    // Build context
                    app::app_context_t ctx;
                    ctx.connection = &conn;
                    ctx.session_id = session_id.c_str();
                    
                    // Call app's init_ui()
                    g_app->vtable.init_ui(&ctx, app_state);
                    return;
                }
                
                if (!session_binary_ready[session_id]) return;
                
                // USER_ACTION
                if (msg_type == static_cast<uint8_t>(MsgType::USER_ACTION)) {
                    auto action = parse_binary_user_action(data.data(), data.size());
                    
                    app::app_context_t ctx;
                    ctx.connection = &conn;
                    ctx.session_id = session_id.c_str();
                    
                    g_app->vtable.handle_action(&ctx, app_state, 
                                                action.component_id.c_str(),
                                                action.action.c_str(), "");
                }
            });
            
            // Close handler
            conn->set_close_handler([session_id](std::shared_ptr<ws::connection>) {
                auto it = session_states.find(session_id);
                if (it != session_states.end()) {
                    // Destroy app state via app's destroy_state()
                    g_app->vtable.destroy_state(it->second);
                    session_states.erase(it);
                }
                session_binary_ready.erase(session_id);
                std::cout << "Session " << session_id << " closed" << std::endl;
            });
            
            // Send HELLO and LOAD_JS_MODULE (unchanged)
            conn->send(build_hello_message(session_id));
            conn->send(build_load_js_module_message());
        });
        
        std::cout << "Server ready at ws://localhost:" << opts.port << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;
        
        ws_server_ptr->start();
        io_context.run();
        
    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
```

---

## 8. Example App Implementation

### 8.1 Counter App (simple example)

```cpp
// counter_app.cpp
#include "app/app_api.h"
#include "app/app_helpers.hpp"
#include <iostream>
#include <cstring>

using namespace streaming;

// App-specific state
struct counter_state {
    int count = 0;
};

// C API Implementation
extern "C" {

const char* app_get_name() {
    return "counter";
}

uint32_t app_get_api_version() {
    return (APP_API_VERSION_MAJOR << 16) | APP_API_VERSION_MINOR;
}

app_state_t app_create_state() {
    return new counter_state();
}

void app_destroy_state(app_state_t state) {
    delete static_cast<counter_state*>(state);
}

void app_init_ui(app_context_t* ctx, app_state_t state) {
    auto* s = static_cast<counter_state*>(state);
    
    // Container
    app::send_element(ctx, ui::elements::div("container")
        .parent("app")
        .class_("container")
        .style("padding: 20px; text-align: center;"));
    
    // Title
    app::send_element(ctx, ui::elements::h1("title")
        .parent("container")
        .text("Counter App"));
    
    // Counter button
    app::send_element(ctx, ui::elements::button("counter-btn")
        .parent("container")
        .class_("btn")
        .text("Count: " + std::to_string(s->count))
        .style("padding: 12px 24px; font-size: 16px;")
        .on("click"));
    
    std::cout << "[counter] UI initialized" << std::endl;
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                       const char* component_id, const char* action,
                       const char* data) {
    auto* s = static_cast<counter_state*>(state);
    
    if (strcmp(action, "click") == 0 && strcmp(component_id, "counter-btn") == 0) {
        s->count++;
        app::update_text(ctx, "counter-btn", 
                        ("Count: " + std::to_string(s->count)).c_str());
    }
}

} // extern "C"
```

### 8.2 Multi-view App (demonstrates internal routing)

```cpp
// my_app.cpp - App with internal routing between views
#include "app/app_api.h"
#include "app/app_helpers.hpp"
#include <iostream>
#include <cstring>

using namespace streaming;

// Multi-view state
struct my_state {
    int current_view = 0;  // 0 = counter, 1 = echo
    int counter = 0;
    char last_input[256] = "";
};

// View: Counter
void init_counter_view(app_context_t* ctx, my_state* s) {
    app::send_element(ctx, ui::elements::div("view-container")
        .parent("app"));
    
    app::send_element(ctx, ui::elements::h2("counter-title")
        .parent("view-container")
        .text("Counter View"));
    
    app::send_element(ctx, ui::elements::button("counter-btn")
        .parent("view-container")
        .text("Count: " + std::to_string(s->counter))
        .on("click"));
    
    app::send_element(ctx, ui::elements::button("switch-view-btn")
        .parent("view-container")
        .text("Switch to Echo")
        .on("click"));
}

void handle_counter_action(app_context_t* ctx, my_state* s,
                           const char* component_id, const char* action) {
    if (strcmp(action, "click") == 0) {
        if (strcmp(component_id, "counter-btn") == 0) {
            s->counter++;
            app::update_text(ctx, "counter-btn", 
                            ("Count: " + std::to_string(s->counter)).c_str());
        }
        else if (strcmp(component_id, "switch-view-btn") == 0) {
            s->current_view = 1;
            // Re-init UI with echo view
            // (in real app, you'd clear old UI first)
        }
    }
}

// View: Echo
void init_echo_view(app_context_t* ctx, my_state* s) {
    // Similar to counter view...
}

void handle_echo_action(app_context_t* ctx, my_state* s,
                        const char* component_id, const char* action) {
    // Handle echo actions...
}

// Main app functions
extern "C" {

const char* app_get_name() { return "multi-view-app"; }

uint32_t app_get_api_version() {
    return (APP_API_VERSION_MAJOR << 16) | APP_API_VERSION_MINOR;
}

app_state_t app_create_state() { return new my_state(); }

void app_destroy_state(app_state_t state) { delete static_cast<my_state*>(state); }

void app_init_ui(app_context_t* ctx, app_state_t state) {
    auto* s = static_cast<my_state*>(state);
    if (s->current_view == 0) {
        init_counter_view(ctx, s);
    } else {
        init_echo_view(ctx, s);
    }
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                       const char* component_id, const char* action,
                       const char* data) {
    auto* s = static_cast<my_state*>(state);
    if (s->current_view == 0) {
        handle_counter_action(ctx, s, component_id, action);
    } else {
        handle_echo_action(ctx, s, component_id, action);
    }
}

} // extern "C"
```

---

## 9. Makefile Changes

### 9.1 Key additions to root Makefile

```makefile
# Shared library target
LIB_NAME = libstreaming.so
LIB_DIR = lib

# Build shared library (all objects except main.cpp)
$(LIB_DIR)/$(LIB_NAME): $(filter-out $(BUILD_DIR)/main.o,$(OBJECTS))
	@mkdir -p $(LIB_DIR)
	$(CXX) -shared -fPIC -o $@ $^ $(LDFLAGS)

# Build app .so (example for default app)
apps/default.so: src/demo/demo.cpp src/demo/counter_demo.cpp src/demo/echo_demo.cpp
	@mkdir -p apps
	$(CXX) -shared -fPIC -o $@ $^ -L./lib -lstreaming -Wl,-rpath,'$$ORIGIN/../lib'

# Clean
clean:
	rm -rf $(BUILD_DIR) $(BIN_NAME) $(LIB_DIR) apps/*.so
```

---

## 10. Build & Run

### 10.1 Build

```bash
make                    # Build server + lib + default app
```

### 10.2 Run

```bash
# Default app
./streaming_server

# Custom app
./streaming_server --app ./my_app.so

# With port
./streaming_server --port 9000 --app ./apps/counter.so
```

---

## 11. Summary

### Uproszczenia względem wersji multi-app:

1. **Brak `app_registry`** - tylko jedna globalna zmienna `g_app`
2. **Brak routingu między aplikacjami** - aplikacja może mieć wewnętrzny routing
3. **Prostszy CLI** - tylko `--app <path>`
4. **Mniej kodu** - mniej abstrakcji, prostsza implementacja

### Jeśli ktoś potrzebuje wielu "aplikacji":

1. Implementuje wewnętrzny routing w swojej aplikacji .so
2. Przechowuje `current_view` w stanie
3. `handle_action` deleguje do odpowiedniego widoku
4. Pełna kontrola nad przełączaniem widoków

---

*Document generated: 2026-03-10*
*Author: Kilo Code Architect*