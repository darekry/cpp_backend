# App Architecture: Single .so Loading

## Wersja: 1.2 (Skondensowana)
## Data: 2026-03-10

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
    uint32_t app_get_api_version(void);
    app_state_t app_create_state(void);
    void app_destroy_state(app_state_t state);
    void app_init_ui(app_context_t* ctx, app_state_t state);
    void app_handle_action(app_context_t* ctx, app_state_t state,
                          const char* component_id, const char* action, const char* data);
}
```

### Kluczowe typy

| Typ | Opis |
|-----|------|
| `app_state_t` | Opaque pointer - stan aplikacji (własność aplikacji) |
| `app_context_t` | Kontekst przekazywany do funkcji (connection, session_id) |
| `app_vtable_t` | Tabela wskaźników do funkcji (ładowana przez dlsym) |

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
├── apps/default.so           # Skompilowane aplikacje
├── lib/libstreaming.so       # Współdzielona biblioteka
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania
│   │   ├── app_api.h         # C API definition
│   │   ├── app_helpers.hpp   # C++ helpers
│   │   ├── app_loader.hpp/cpp # Loader (dlopen/dlsym)
│   │   └── cli.hpp/cpp       # CLI parsing
│   ├── apps/                 # Kod źródłowy aplikacji
│   │   └── default_app.cpp   # Domyślna aplikacja
│   ├── demo/                 # Demo (counter, echo)
│   ├── ws/                   # WebSocket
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

```bash
make            # Build server + libstreaming.so + apps/default.so
make clean      # Clean
```

---

*Zobacz pełną implementację w: `src/app/app_api.h`, `src/app/app_loader.cpp`, `src/apps/default_app.cpp`*