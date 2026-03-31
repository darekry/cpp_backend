# Streaming Frontend Framework - Poradnik Tworzenia Aplikacji

## Wprowadzenie

Streaming Frontend Framework to edukacyjny projekt demonstrujący architekturę "server-driven UI", gdzie:
- **Aplikacje są bibliotekami .so** ładowanymi dynamicznie przez serwer
- **UI jest przesyłane przez WebSocket** - serwer kontroluje renderowanie
- **Protokół binarny** zapewnia efektywną komunikację (~65% redukcja rozmiaru)
- **C API** gwarantuje ABI compatibility między kompilatorami

Ten poradnik pokazuje **JAK tworzyć aplikacje** wykorzystując Streaming Server.

---

## Quick Start

### Instalacja Zależności

**Ubuntu/Debian:**
```bash
sudo apt install build-essential libasio-dev libssl-dev
```

**Fedora:**
```bash
sudo dnf install gcc-c++ make asio-devel openssl-devel
```

### Kompilacja

```bash
make            # Build server + libstreaming.so + apps/default.so
make clean      # Clean all
make run        # Build i uruchom serwer
```

### Uruchomienie

```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./apps/chat.so # Aplikacja czatu
./streaming_server --port 9000          # Inny port
```

Otwórz `public/bootstrap-binary.html` w przeglądarce.

---

## Tworzenie Aplikacji

### Struktura Pliku Aplikacji

Każda aplikacja to pojedynczy plik `.cpp` w `src/apps/`:

```
src/apps/my_app.cpp    →    apps/my_app.so
```

### Wymagane Funkcje C API

Każda aplikacja **musi** implementować 6 funkcji:

```cpp
extern "C" {
    // 1. Nazwa aplikacji (identyfikator)
    const char* app_get_name(void);
    
    // 2. Wersja API dla kompatybilności
    uint32_t app_get_api_version(void);
    
    // 3. Tworzenie stanu per-sesja (on connect)
    app_state_t app_create_state(void);
    
    // 4. Usuwanie stanu (on disconnect)
    void app_destroy_state(app_state_t state);
    
    // 5. Inicjalizacja UI (po połączeniu)
    void app_init_ui(app_context_t* ctx, app_state_t state);
    
    // 6. Obsługa akcji użytkownika
    void app_handle_action(app_context_t* ctx, app_state_t state,
                          const char* component_id, uint8_t action,
                          const char* data);
}
```

### Minimalna Aplikacja (~30 linii)

```cpp
// src/apps/minimal_app.cpp
#include "../app/app_api.h"
#include "../app/app_helpers.hpp"
#include <cstring>

struct my_state { int counter = 0; };

extern "C" {

const char* app_get_name() { return "minimal"; }

uint32_t app_get_api_version() { 
    return (APP_API_VERSION_MAJOR << 16) | APP_API_VERSION_MINOR; 
}

app_state_t app_create_state() { return new my_state(); }

void app_destroy_state(app_state_t state) { 
    delete static_cast<my_state*>(state); 
}

void app_init_ui(app_context_t* ctx, app_state_t state) {
    auto* s = static_cast<my_state*>(state);
    
    // Container
    app::send_element(ctx, ui::elements::div("app")
        .style("padding: 20px; text-align: center;"));
    
    // Button z data-id dla szybkich aktualizacji
    app::send_element(ctx, ui::elements::button("btn")
        .parent("app")
        .text("Count: 0")
        .attr("data-id", "0")  // Binding dla DATA_UPDATE
        .on("click"));
}

void app_handle_action(app_context_t* ctx, app_state_t state,
                      const char* component_id, uint8_t action,
                      const char* data) {
    auto* s = static_cast<my_state*>(state);
    
    if (action == APP_ACTION_CLICK && strcmp(component_id, "btn") == 0) {
        s->counter++;
        // Szybka aktualizacja przez DATA_UPDATE
        app::send_data_update_int32(ctx, 0, s->counter);
    }
}

} // extern "C"
```

### Linkowanie z libstreaming.so

Aplikacja musi być linkowana z `-lstreaming`:

```makefile
# W Makefile
apps/my_app.so: src/apps/my_app.cpp lib/libstreaming.so
    $(CXX) -shared -fPIC -o $@ $< -Llib -lstreaming
```

---

## API Reference

### Typy

| Typ | Opis |
|-----|------|
| `app_state_t` | Opaque pointer - stan aplikacji (własność aplikacji) |
| `app_context_t` | Kontekst sesji (connection, session_id) |

### Helper Functions (C++)

Dostępne przez `#include "../app/app_helpers.hpp"`:

```cpp
namespace streaming::app {

// Pobierz connection z context
std::shared_ptr<ws::connection> get_connection(app_context_t* ctx);

// Wyślij element UI
void send_element(app_context_t* ctx, const ui::element& elem);

// Aktualizuj tekst elementu
void update_text(app_context_t* ctx, const char* id, const char* text);

// Szybkie aktualizacje przez DATA_UPDATE
void send_data_update_int32(app_context_t* ctx, uint16_t data_id, int32_t value);
void send_data_update_uint32(app_context_t* ctx, uint16_t data_id, uint32_t value);
void send_data_update_float64(app_context_t* ctx, uint16_t data_id, double value);

}
```

### Kody Akcji (`app_action_t`)

| Akcja | Kod | Opis | Data |
|-------|-----|------|------|
| `APP_ACTION_CLICK` | 0x01 | Kliknięcie | - |
| `APP_ACTION_INPUT` | 0x02 | Zmiana input | `{value: "..."}` |
| `APP_ACTION_CHANGE` | 0x03 | Checkbox/select | `{checked: true}` |
| `APP_ACTION_KEYDOWN` | 0x07 | Klawisz wciśnięty | `{key: "Enter", code: "Enter"}` |
| `APP_ACTION_KEYUP` | 0x08 | Klawisz puszczony | `{key: "Enter"}` |

---

## UI Elements

### Fluent API

```cpp
app::send_element(ctx, ui::elements::button("my-btn")
    .parent("container")       // ID rodzica
    .text("Click me")          // Tekst
    .style("color: red;")      // CSS inline
    .attr("disabled", "true")  // Atrybut HTML
    .on("click")               // Rejestracja zdarzenia
    .on("keydown"));           // Można chainować wiele zdarzeń
```

### Dostępne Elementy

```cpp
ui::elements::div(id)      // <div>
ui::elements::span(id)     // <span>
ui::elements::button(id)   // <button>
ui::elements::input(id)    // <input>
ui::elements::h1(id)       // <h1>
ui::elements::h2(id)       // <h2>
ui::elements::h3(id)       // <h3>
ui::elements::p(id)        // <p>
ui::elements::a(id)        // <a>
```

### Aktualizacje

**UPDATE_COMPONENT** - aktualizacja tekstu:
```cpp
app::update_text(ctx, "element-id", "Nowy tekst");
```

**DATA_UPDATE** - szybka aktualizacja wartości (przez `data-id`):
```cpp
// Tworzenie z data-id
app::send_element(ctx, ui::elements::span("counter")
    .attr("data-id", "0")  // Rejestracja bindingu
    .text("0"));

// Aktualizacja wartości (bez pełnego LOAD_COMPONENT)
app::send_data_update_int32(ctx, 0, 42);
```

**REMOVE_COMPONENT** - usunięcie elementu:
```cpp
auto conn = app::get_connection(ctx);
auto msg = binary::build_remove_component("element-id");
conn->send_binary(msg);
```

---

## Thread Safety

### Global State

Aplikacje z globalnym stanem (współdzielonym między sesjami) muszą używać mutexów:

```cpp
#include <shared_mutex>

static std::map<std::string, Room> g_rooms;
static std::shared_mutex g_rooms_mutex;

// Read operation
void get_room(const std::string& id) {
    std::shared_lock lock(g_rooms_mutex);  // Read lock
    auto it = g_rooms.find(id);
    // ...
}

// Write operation
void add_room(const std::string& id, Room room) {
    std::unique_lock lock(g_rooms_mutex);  // Write lock
    g_rooms[id] = room;
}
```

### Kolejność Lockowania

**Zawsze lockuj w tej kolejności** (aby uniknąć deadlock):
1. `g_base_mutex` (zasoby, struktury)
2. `g_contributions_mutex` (statystyki graczy)
3. `g_sessions_mutex` (sesje graczy)

### RAII Helpers

```cpp
// Exclusive lock (write)
streaming::app::global_state_lock lock;

// Shared lock (read)
streaming::app::global_state_shared_lock lock;
```

---

## Build & Run

### Dodanie Aplikacji do Makefile

```makefile
# 1. Dodaj target
apps/my_app.so: src/apps/my_app.cpp lib/libstreaming.so
	$(CXX) -shared -fPIC $(CXXFLAGS) -o $@ $< -Llib -lstreaming

# 2. Dodaj do 'all'
all: streaming_server lib/libstreaming.so apps/default.so apps/my_app.so
```

### CLI Options

```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./apps/my_app.so  # Własna aplikacja
./streaming_server --port 9000          # Inny port (domyślnie 8089)
./streaming_server --threads 4          # Liczba wątków (domyślnie auto)
./streaming_server --help               # Pomoc
```

---

## Przykładowe Aplikacje

| Aplikacja | Plik | Opis |
|-----------|------|------|
| **Default** | [`src/apps/default_app.cpp`](src/apps/default_app.cpp) | Counter + Echo - najprostszy przykład |
| **Chat** | [`src/apps/chat_app.cpp`](src/apps/chat_app.cpp) | Czat wielopokojowy - global state, broadcast |
| **Mars Base** | [`src/apps/mars_base_app.cpp`](src/apps/mars_base_app.cpp) | Gra idle/simulation - tick system, MMO-lite |

### Uruchomienie Przykładów

```bash
# Default (counter + echo)
./streaming_server

# Chat wielopokojowy
./streaming_server --app ./apps/chat.so

# Mars Base Simulator
./streaming_server --app ./apps/mars_base.so
```

---

## Debugging

### GDB

```bash
make CXXFLAGS="-g -O0"
gdb ./streaming_server
```

### Thread Sanitizer

```bash
make CXXFLAGS="-g -O1 -fsanitize=thread"
./streaming_server --threads 4
```

### Sprawdzenie Symboli .so

```bash
nm -D apps/default.so | grep app_
# app_get_name, app_create_state, app_init_ui, etc.
```

### Valgrind

```bash
valgrind --leak-check=full ./streaming_server
```

---

## Architektura

```
┌─────────────────────────────────────────────────────────────────┐
│                         BROWSER (Client)                        │
│  Bootstrap HTML → WS Client → Component Renderer → DOM         │
└─────────────────────────────────────────────────────────────────┘
                              │ WebSocket (Binary)
                              ▼
┌─────────────────────────────────────────────────────────────────┐
│                      SERVER (C++)                               │
│  HTTP Server → WS Server → App Loader → App .so                 │
└─────────────────────────────────────────────────────────────────┘
```

### Przepływ Danych

1. **Browser**: `GET /` → Bootstrap HTML (~2KB)
2. **Browser**: WS connect → Server: `HELLO`
3. **Server**: `LOAD_JS_MODULE` (binary client code)
4. **Client**: eval(code), switch to binary mode
5. **App**: `app_create_state()` → `app_init_ui()`
6. **Server**: `LOAD_COMPONENT` (binary) → Client render
7. **User**: Click → `USER_ACTION` → `app_handle_action()`
8. **Server**: `UPDATE_COMPONENT` → Client update

---

## Dokumentacja

- **C API**: [`src/app/app_api.h`](src/app/app_api.h)
- **Helpers**: [`src/app/app_helpers.hpp`](src/app/app_helpers.hpp)
- **Binary Protocol**: [`.kilocode/rules/memory-bank/binary-protocol.md`](.kilocode/rules/memory-bank/binary-protocol.md)
- **App Architecture**: [`.kilocode/rules/memory-bank/app-architecture.md`](.kilocode/rules/memory-bank/app-architecture.md)
- **Data Binding**: [`.kilocode/rules/memory-bank/data-binding.md`](.kilocode/rules/memory-bank/data-binding.md)

---

## Benchmark

```bash
python benchmark/benchmark.py --clients 10 --requests 100
```

**Wyniki referencyjne:**
- ~21,000 req/s (single-threaded)
- ~60,000+ req/s (4 threads)
- 0.06ms latencja

---

*Streaming Frontend Framework - Projekt edukacyjny*