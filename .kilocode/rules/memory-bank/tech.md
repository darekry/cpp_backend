# Tech: Streaming Frontend Framework

## Stos Technologiczny

### Backend
| Technologia | Wersja | Przeznaczenie |
|-------------|--------|---------------|
| **C++** | C++23 | Główny język implementacji |
| **ASIO** | standalone | Asynchroniczny I/O |
| **OpenSSL** | - | SHA1 dla WebSocket handshake |
| **dlfcn** | POSIX | Dynamic loading (.so) - dlopen/dlsym |

### Frontend
- Vanilla JavaScript (ES6+)
- WebSocket API
- DOM API

### Build & Tools
- Make, GDB, Valgrind

---

## Konfiguracja Środowiska

### Instalacja Zależności (Ubuntu/Debian)
```bash
sudo apt install build-essential libasio-dev libssl-dev
```

### Instalacja Zależności (Fedora)
```bash
sudo dnf install gcc-c++ make asio-devel openssl-devel
```

---

## Build System

### Kompilacja
```bash
make            # Build server + libstreaming.so + wszystkie aplikacje
make clean      # Clean
make run        # Build i uruchom
```

### Kompilacja pojedynczej aplikacji
```bash
make -C src/apps/default    # Build tylko default.so
make -C src/apps/chat       # Build tylko chat.so
```

### Debug Build
```bash
make CXXFLAGS="-g -O0"
```

---

## CLI Options

```bash
./streaming_server                      # Domyślnie: ./apps/default.so, auto threads
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
./streaming_server --threads 4          # Ręczne ustawienie liczby wątków
./streaming_server --tls                # Włącz TLS/WSS
./streaming_server --cert ./certs/server.crt  # Ścieżka do certyfikatu
./streaming_server --key ./certs/server.key   # Ścieżka do klucza
./streaming_server --help               # Pomoc
```

---

## Architektura .so

### Biblioteka libstreaming.so
- `ui::element` - Fluent API dla komponentów UI
- `ui::update` - Aktualizacje komponentów (update_text, update_style)
- `ws::connection` - WebSocket connection
- `binary::BinaryReader/Writer` - Binary protocol

### Aplikacje .so
- Linkowane z `-lstreaming`
- Implementują C API (`app_api.h`)
- Ładowane dynamicznie przez `dlopen`
- Ścieżka: `./apps/<name>.so`

---

## Helper Functions

### Parsowanie USER_ACTION

Parametr `data` w `app_handle_action()` to binarnie serializowana ValueMap. Używaj:

```cpp
#include "../binary/user_action.hpp"

void handle_input_change(app_context_t* ctx, const char* data) {
    ValueMap data_map = parse_action_data_binary(data);
    
    std::string text = get_map_string(data_map, "value", "");
    double number = get_map_float64(data_map, "valueAsNumber", 0.0);
}
```

### Dostępne w `src/binary/user_action.hpp`

| Funkcja | Opis |
|---------|------|
| `get_map_bool(map, key, default)` | Pobiera wartość bool |
| `get_map_int32(map, key, default)` | Pobiera wartość int32 |
| `get_map_float64(map, key, default)` | Pobiera wartość float64 |
| `get_map_string(map, key, default)` | Pobiera wartość string |

### Dostępne w `src/app/app_helpers.hpp`

| Funkcja | Opis |
|---------|------|
| `get_action_bool(data, key, default)` | Wrapper: parse + get_map_bool |
| `get_action_int32(data, key, default)` | Wrapper: parse + get_map_int32 |
| `get_action_float64(data, key, default)` | Wrapper: parse + get_map_float64 |
| `get_action_string(data, key, default)` | Wrapper: parse + get_map_string |
| `send_element(ctx, elem)` | Wyślij element |
| `update_text(ctx, numeric_id, text)` | Zaktualizuj tekst (uint32 numeric_id) |
| `send_data_update_int32(ctx, id, value)` | DATA_UPDATE int32 |
| `send_data_update_uint32(ctx, id, value)` | DATA_UPDATE uint32 |
| `send_data_update_float64(ctx, id, value)` | DATA_UPDATE float64 |

---

## Mapowanie typów HTML → Binary

| Element HTML | Zdarzenie | Klucz | Typ binarny |
|--------------|-----------|-------|-------------|
| `<input type="text">` | input | `value` | STRING |
| `<input type="range">` | input | `valueAsNumber` | FLOAT64 |
| `<input type="number">` | input | `valueAsNumber` | FLOAT64 |
| `<input type="checkbox">` | change | `checked` | BOOL |
| `<select>` | change | `value` | STRING |
| `<select>` | change | `selectedIndex` | INT32 |
| `<textarea>` | input | `value` | STRING |
| dowolny | keydown | `key`, `code`, `altKey`, ... | STRING, BOOL |

---

## Data Binding

### Szybkie aktualizacje przez `data-id`

```cpp
// Tworzenie elementu z data-id
app::send_element(ctx, ui::elements::button("counter-btn")
    .numeric_id(1)          // numeric_id dla routingu akcji
    .text("Count: 0")
    .attr("data-id", "0")   // Rejestracja bindingu dla DATA_UPDATE
    .on("click"));

// Szybka aktualizacja wartości
app::send_data_update_int32(ctx, 0, new_value);
```

### Aktualizacja tekstu przez `UPDATE_COMPONENT`

```cpp
app::update_text(ctx, numeric_id, "Nowy tekst");  // uint32 numeric_id
```

### Rejestracja zdarzeń

```cpp
.on("click")    // Button z kliknięciem
.on("input")    // Input z input
.on("keydown")  // Keyboard
```

---

## Kody akcji (app_action_t)

| Akcja | Kod | Opis |
|-------|-----|------|
| `APP_ACTION_CLICK` | 0x01 | Kliknięcie |
| `APP_ACTION_INPUT` | 0x02 | Zmiana wartości input |
| `APP_ACTION_CHANGE` | 0x03 | Zmiana (checkbox, select) |
| `APP_ACTION_FOCUS` | 0x04 | Fokus |
| `APP_ACTION_BLUR` | 0x05 | Utrata fokusa |
| `APP_ACTION_SUBMIT` | 0x06 | Wysłanie formularza |
| `APP_ACTION_KEYDOWN` | 0x07 | Wciśnięcie klawisza |
| `APP_ACTION_KEYUP` | 0x08 | Puszczenie klawisza |

---

## Standardy Kodowania

- Rozszerzenia plików: `.cpp` i `.hpp`
- Funkcje: `snake_case()`
- Klasy: `PascalCase`
- Stałe: `UPPER_SNAKE_CASE`
- RAII dla zarządzania zasobami
- C API dla aplikacji .so (`extern "C"`)

---

## Debugging

### GDB
```bash
make CXXFLAGS="-g -O0"
gdb ./streaming_server
```

### Valgrind
```bash
valgrind --leak-check=full ./streaming_server
```

### Thread Sanitizer
```bash
make CXXFLAGS="-g -O1 -fsanitize=thread"
./streaming_server --threads 4
```

### Sprawdzenie symboli w .so
```bash
nm -D lib/libstreaming.so | grep <symbol>
nm -D apps/default.so | grep app_
```

---

## Techniczne Ograniczenia

- TLS/WSS opcjonalne (--tls, --cert, --key)
- Brak persystencji (stan w RAM)
- Jedna aplikacja .so na cały serwer
- Tylko nowoczesne przeglądarki (ES6+)

---

## Workflow Development

```bash
make                        # Kompilacja
./streaming_server          # Uruchomienie (port 8089)
# Browser: http://localhost:8089