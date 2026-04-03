# Architecture: Streaming Frontend Framework

## Overview Systemu

System składa się z trzech głównych warstw:
1. **Backend (C++)** - Serwer HTTP + WebSocket + Component Registry
2. **Transport** - Protokół binarny przez WebSocket (z JSON bootstrap)
3. **Frontend (Vanilla JS)** - Minimalny bootstrap obsługujący komunikaty WS

---

## Diagram Architektury Systemu

```
┌─────────────────────────────────────────────────────────────────┐
│                         BROWSER (Client)                        │
│  Bootstrap HTML → WS Client → Component Renderer → DOM         │
└─────────────────────────────────────────────────────────────────┘
                              │ WebSocket (Binary)
                              ▼
┌─────────────────────────────────────────────────────────────────┐
│                      SERVER (C++)                               │
│  HTTP Server → WS Server → App Loader → App .so                │
│                                                                 │
│  IO THREAD POOL (N threads)                                     │
│  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐          │
│  │ Thread 1 │ │ Thread 2 │ │ Thread 3 │ │ Thread N │          │
│  └──────────┘ └──────────┘ └──────────┘ └──────────┘          │
│                                                                 │
│  STRAND PER CONNECTION (serializacja handlerów)                │
│  SHARED STATE: session_states, connections_ (mutex protected)  │
└─────────────────────────────────────────────────────────────────┘
                              │ dlopen/dlsym
                              ▼
┌─────────────────────────────────────────────────────────────────┐
│                      APPLICATION .so                            │
│  C API: app_get_name(), app_create_state(), app_init_ui(),     │
│         app_handle_action(numeric_id, action, data)            │
│  LINKED WITH -lstreaming                                        │
└─────────────────────────────────────────────────────────────────┘
```

---

## Komponenty Backendu

### WebSocket Server (`src/ws/`)
- Template `basic_connection<SocketType, ServerType>` - unifikacja TLS/non-TLS
- `connection.hpp` - typedef: `basic_connection<TcpSocket, server>`
- `ssl_connection.hpp` - typedef: `basic_connection<SslSocket, ssl_server>`
- Strand per connection - serializacja async handlers

### Binary Protocol (`src/binary/`)
- `BinaryReader` / `BinaryWriter` - serializacja binarna (Big Endian)
- `user_action.hpp` - parsowanie USER_ACTION data

### UI Elements (`src/ui/`)
- `ui::element` - Fluent API dla komponentów UI
- `ui::update` - Aktualizacje komponentów

### App Infrastructure (`src/app/`)
- `app_api.h` - C API dla aplikacji .so
- `app_loader` - dlopen/dlsym loader
- `app_helpers.hpp` - helper functions (send_element, update_text)

---

## Architektura Aplikacji .so

### C API (wymagane funkcje)

```cpp
extern "C" {
    const char* app_get_name(void);
    uint32_t app_get_api_version(void);  // Returns 0x0105
    app_state_t app_create_state(void);
    void app_destroy_state(app_state_t state);
    void app_init_ui(app_context_t* ctx, app_state_t state);
    void app_handle_action(app_context_t* ctx, app_state_t state,
                          uint32_t numeric_id, uint8_t action, const char* data);
}
```

### Kluczowe typy

| Typ | Opis |
|-----|------|
| `app_state_t` | Opaque pointer - stan aplikacji (własność aplikacji) |
| `app_context_t` | Kontekst (connection, session_id) |
| `numeric_id` | uint32 - ID komponentu dla routingu akcji |

### numeric_id w ui::element

Komponenty interaktywne muszą mieć przypisany `numeric_id`:

```cpp
app::send_element(ctx, ui::elements::button("btn")
    .numeric_id(1)    // Wymagane dla komponentów interaktywnych
    .text("Click me")
    .on("click"));

// Routing przez switch
void app_handle_action(app_context_t* ctx, app_state_t state,
                      uint32_t numeric_id, uint8_t action, const char* data) {
    switch (numeric_id) {
        case 1: handle_button_click(ctx, data); break;
        case 2: handle_input_change(ctx, data); break;
    }
}
```

### Przepływ danych

```
main.cpp → app_loader.load(path) → dlopen/dlsym
→ app_create_state() (per connection)
→ app_init_ui() (po BINARY_MODE_READY)
→ app_handle_action() (na USER_ACTION)
→ app_destroy_state() (na disconnect)
```

---

## Wielowątkowość (IO Thread Pool)

### Konfiguracja
- Domyślnie: `std::thread::hardware_concurrency()` wątków
- CLI: `--threads N` dla ręcznego ustawienia
- Strand per connection - serializacja handlerów dla jednego połączenia

### Thread-Safety
- `session_states` - `std::shared_mutex`
- `connections_` - `std::shared_mutex` (read lock dla broadcast)
- Aplikacje .so muszą używać mutex dla global state

### Kolejność lockowania (unikanie deadlock)
connections → sessions → rooms

---

## Protokół Binarny

### Nagłówek ramki (8 bajtów)

| Offset | Size | Field       | Description              |
|--------|------|-------------|--------------------------|
| 0      | 1    | version     | Wersja protokołu (0x01)  |
| 1      | 1    | msg_type    | Typ komunikatu           |
| 2      | 1    | flags       | Flagi dodatkowe          |
| 3      | 1    | reserved    | Zarezerwowane (0x00)     |
| 4      | 4    | payload_len | Długość payload (uint32) |

### Typy komunikatów (msg_type)

| Kod | Nazwa            | Kierunek       | Format   |
|-----|------------------|----------------|----------|
| 0x01| HELLO            | Server → Client| JSON     |
| 0x02| LOAD_COMPONENT   | Server → Client| Binary   |
| 0x03| UPDATE_COMPONENT | Server → Client| Binary   |
| 0x04| REMOVE_COMPONENT | Server → Client| Binary   |
| 0x05| DATA_UPDATE      | Server → Client| Binary   |
| 0x06| EXECUTE_SCRIPT   | Server → Client| Binary   |
| 0x07| USER_ACTION      | Client → Server| Binary   |
| 0x08| ERROR            | Bidirectional  | Binary   |
| 0x09| LOAD_JS_MODULE   | Server → Client| JSON     |
| 0x0A| LOAD_THEME       | Server → Client| Binary   |
| 0x10| BINARY_MODE_READY| Client → Server| Binary   |

### USER_ACTION Payload

| Pole       | Typ   | Opis                    |
|------------|-------|-------------------------|
| numeric_id | uint32| ID komponentu           |
| action     | uint8 | Kod akcji (0x01-0x08)   |
| data       | map   | Binarnie serializowana  |

### Kody akcji (action)

| Kod | Akcja   | Opis                    |
|-----|---------|-------------------------|
| 0x01| click   | Kliknięcie              |
| 0x02| input   | Zmiana wartości input   |
| 0x03| change  | Zmiana (checkbox, select)|
| 0x04| focus   | Fokus                   |
| 0x05| blur    | Utrata fokusa           |
| 0x06| submit  | Wysłanie formularza     |
| 0x07| keydown | Wciśnięcie klawisza     |
| 0x08| keyup   | Puszczenie klawisza     |

### Value Type Enum (w data map)

| Kod | Typ      |
|-----|----------|
| 0x00| NULL     |
| 0x01| STRING   |
| 0x02| INT32    |
| 0x03| FLOAT64  |
| 0x04| BOOL     |
| 0x05| ARRAY    |
| 0x06| MAP      |
| 0x07| UINT32   |
| 0x08| COLOR    |
| 0x09| DIMENSION|

### Redukcja rozmiaru (JSON vs Binary)

| Komunikat       | JSON | Binary | Redukcja |
|-----------------|------|--------|----------|
| LOAD_COMPONENT  | ~230 | 82     | 65%      |
| UPDATE_COMPONENT| ~120 | 38     | 68%      |
| USER_ACTION     | ~94  | 21     | 78%      |

---

## Kluczowe Decyzje Architektoniczne

| Decyzja | Wybór | Uzasadnienie |
|---------|-------|--------------|
| WebSocket | Własna implementacja | Cel edukacyjny, minimalizm |
| Format komunikatów | Binary (z JSON bootstrap) | Redukcja rozmiaru ~65% |
| Event Loop | IO Thread Pool (ASIO) | Wydajność wielordzeniowa |
| Rendering | Server-driven | Minimalna logika klienta |
| Aplikacje | .so ładowane dynamicznie | Rekompilacja bez restartu |
| Action routing | numeric_id (uint32) | Szybki switch zamiast strcmp |

---

## Wzorce Projektowe

- **Registry Pattern** - Component Registry
- **Observer Pattern** - Klient nasłuchuje komunikatów WS
- **Command Pattern** - USER_ACTION jako komendy
- **Strategy Pattern** - Różne handlery akcji

---

## Struktura Plików

```
cpp_backend/
├── apps/                     # Skompilowane aplikacje .so
│   ├── default.so, chat.so, mars_base.so
├── lib/libstreaming.so       # Współdzielona biblioteka
├── public/js/binary-client.js
├── src/
│   ├── main.cpp              # Serwer (IO thread pool)
│   ├── app/                  # C API, loader, helpers, CLI
│   ├── apps/                 # Modularny build aplikacji
│   ├── ws/                   # WebSocket (basic_connection template)
│   ├── binary/               # Binary protocol
│   ├── ui/                   # UI elements
│   └── components/           # Component model
```

---

*Implementacja: `src/main.cpp`, `src/app/app_api.h`, `src/ws/basic_connection.hpp`, `src/binary/user_action.hpp`*