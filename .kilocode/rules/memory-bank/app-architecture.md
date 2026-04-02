# App Architecture: Single .so Loading

## Wersja: 1.3 (API v1.5 - numeric_id)
## Data: 2026-04-02

---

## 1. Overview

Architektura pozwala na:
- **Budowanie aplikacji jako osobne biblioteki .so** - możliwa rekompilacja samej aplikacji bez rekompilacji serwera
- **Ładowanie .so przez parametr CLI** - `./streaming_server --app ./my_app.so`
- **Domyślna aplikacja** - `./apps/default.so` jeśli nie podano parametru
- **Jedna aplikacja na cały serwer** - aplikacja może mieć wewnętrzny routing

### Kluczowe Decyzje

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
│  CLI PARSER → APP LOADER (dlopen/dlsym) → SINGLE LOADED APP (g_app)         │
│                                                                             │
│  SESSION STATE (per-connection)                                             │
│  - app_state_t state (opaque pointer, owned by app)                        │
│  - Created by app_create_state() on connect                                │
│  - Destroyed by app_destroy_state() on disconnect                          │
└─────────────────────────────────────────────────────────────────────────────┘
                                     │
                                     │ dlopen/dlsym
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│                      APPLICATION .so (my_app.so)                            │
├─────────────────────────────────────────────────────────────────────────────┤
│  C API (extern "C")                                                         │
│  - app_get_name()                                                           │
│  - app_create_state() / app_destroy_state()                                │
│  - app_init_ui()                                                            │
│  - app_handle_action()                                                      │
│                                                                             │
│  LINKED WITH -lstreaming                                                    │
│  - ui::element, ui::update, ws::connection, binary::BinaryWriter           │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## 3. C API

### Wymagane funkcje (sygnatury)

```cpp
extern "C" {
    const char* app_get_name(void);
    uint32_t app_get_api_version(void);  // Returns 0x0105 for v1.5
    app_state_t app_create_state(void);
    void app_destroy_state(app_state_t state);
    void app_init_ui(app_context_t* ctx, app_state_t state);
    
    // API v1.5: numeric_id (uint32_t) zamiast component_id (string)
    void app_handle_action(app_context_t* ctx, app_state_t state,
                          uint32_t numeric_id, uint8_t action, const char* data);
}
```

### Kluczowe typy

| Typ | Opis |
|-----|------|
| `app_state_t` | Opaque pointer - stan aplikacji (własność aplikacji) |
| `app_context_t` | Kontekst przekazywany do funkcji (connection, session_id) |
| `app_vtable_t` | Tabela wskaźników do funkcji (ładowana przez dlsym) |

### numeric_id w ui::element

Komponenty interaktywne muszą mieć przypisany `numeric_id` przez metodę `.numeric_id()`:

```cpp
// Przykład: Button z numeric_id = 1
app::send_element(ctx, ui::elements::button("btn")
    .numeric_id(1)    // Wymagane dla komponentów interaktywnych
    .text("Click me")
    .on("click"));

// W app_handle_action - szybki routing przez switch
void app_handle_action(app_context_t* ctx, app_state_t state,
                      uint32_t numeric_id, uint8_t action, const char* data) {
    switch (numeric_id) {
        case 1: handle_button_click(ctx, data); break;
        case 2: handle_input_change(ctx, data); break;
        // ...
    }
}
```

### Helper functions (C++)

```cpp
namespace streaming::app {
    std::shared_ptr<ws::connection> get_connection(app_context_t* ctx);
    void send_element(app_context_t* ctx, ui::element&& elem);
    void update_text(app_context_t* ctx, const char* id, const char* text);
}
```

---

## 4. Przepływ Danych

```
main.cpp → app_loader.load(path) → dlopen/dlsym
→ g_app->vtable.create_state() (per connection)
→ g_app->vtable.init_ui() (po BINARY_MODE_READY)
→ g_app->vtable.handle_action() (na USER_ACTION)
→ g_app->vtable.destroy_state() (na disconnect)
```

---

## 5. Struktura Plików

```
cpp_backend/
├── apps/                     # Skompilowane aplikacje .so
│   ├── default.so            # Domyślna aplikacja
│   ├── chat.so               # Aplikacja czatu
│   └── mars_base.so          # Gra Mars Base
├── lib/libstreaming.so       # Współdzielona biblioteka
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania
│   │   ├── app_api.h         # C API definition
│   │   ├── app_helpers.hpp   # C++ helpers
│   │   ├── app_loader.hpp/cpp # Loader (dlopen/dlsym)
│   │   └── cli.hpp/cpp       # CLI parsing
│   ├── apps/                 # Modularny build system aplikacji
│   │   ├── Makefile          # Agregujący (deleguje do podkatalogów)
│   │   ├── default/          # Domyślna aplikacja
│   │   │   ├── Makefile
│   │   │   └── default_app.cpp
│   │   ├── chat/             # Aplikacja czatu
│   │   │   ├── Makefile
│   │   │   └── chat_app.cpp
│   │   └── mars_base/        # Gra Mars Base
│   │       ├── Makefile
│   │       └── mars_base_app.cpp
│   ├── ws/                   # WebSocket
│   │   ├── basic_connection.hpp  # Template: unifikacja TLS/non-TLS
│   │   ├── connection.hpp    # Typedef: basic_connection<TcpSocket, server>
│   │   ├── ssl_connection.hpp # Typedef: basic_connection<SslSocket, ssl_server>
│   │   ├── server.hpp/cpp    # Non-TLS server
│   │   ├── ssl_server.hpp/cpp # TLS server
│   │   └── frame.hpp/cpp     # WS framing
│   ├── binary/               # Binary protocol
│   └── ui/                   # UI elements
```

---

## 6. CLI

```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
./streaming_server --help               # Pomoc
```

---

## 7. Build

### Modularny Build System
Każda aplikacja ma własny Makefile w podkatalogu `src/apps/<name>/`:
- `src/apps/Makefile` - agregujący, deleguje do podkatalogów
- `src/apps/default/Makefile` - buduje `apps/default.so`
- `src/apps/chat/Makefile` - buduje `apps/chat.so`
- `src/apps/mars_base/Makefile` - buduje `apps/mars_base.so`

### Kompilacja
```bash
make            # Build server + libstreaming.so + wszystkie aplikacje
make clean      # Clean wszystkich artefaktów
```

### Kompilacja pojedynczej aplikacji
```bash
make -C src/apps/default    # Build tylko default.so
make -C src/apps/chat       # Build tylko chat.so
```

---

*Zobacz pełną implementację w: `src/app/app_api.h`, `src/app/app_loader.cpp`, `src/apps/default_app.cpp`*