# Binary First: Zasady Komunikacji

## Wersja: 1.1 (API v1.5 - numeric_id)
## Data: 2026-04-02

---

## Zasada Główna

**Wszystka komunikacja używa formatu binarnego jako domyślnego.**

JSON jest używany **tylko** dla komunikatów bootstrap (HELLO, LOAD_JS_MODULE), które są wysyłane przed przełączeniem klienta w tryb binarny.

---

## USER_ACTION Data Format

### Sygnatura C API (v1.5)

```cpp
void app_handle_action(app_context_t* ctx, app_state_t state,
                       uint32_t numeric_id,      // API v1.5: numeric_id zamiast component_id
                       uint8_t action,           // ActionCode (0x01-0x08)
                       const char* data);        // Binary-serialized ValueMap
```

### Format parametru `data`

Parametr `data` w [`app_handle_action()`](src/app/app_api.h:85) to **binarnie serializowana ValueMap** (nie JSON!).

**Struktura binarna:**
```
[uint16 count] - liczba par key-value
Dla każdej pary:
  [string key]     - klucz (length-prefixed UTF-8)
  [uint8 type]     - typ wartości (Value Type Enum)
  [value]          - wartość zgodnie z typem
```

### Parsowanie danych

Używaj [`parse_action_data_binary()`](src/binary/user_action.hpp:135):

```cpp
#include "../binary/user_action.hpp"

void app_handle_action(app_context_t* ctx, app_state_t state,
                       uint32_t numeric_id, uint8_t action,
                       const char* data) {
    // Szybki routing przez switch
    switch (numeric_id) {
        case 1: handle_button_click(ctx, data); break;
        case 2: handle_input_change(ctx, data); break;
        // ...
    }
}

void handle_input_change(app_context_t* ctx, const char* data) {
    // Parsuj binarną mapę
    ValueMap data_map = parse_action_data_binary(data);
    
    // Pobierz wartości z odpowiednimi typami
    std::string text = get_map_string(data_map, "value", "");
    double number = get_map_float64(data_map, "valueAsNumber", 0.0);
}
```

---

## Helper Functions

### Dostępne w `src/binary/user_action.hpp`

| Funkcja | Opis |
|---------|------|
| `get_map_bool(map, key, default)` | Pobiera wartość bool |
| `get_map_int32(map, key, default)` | Pobiera wartość int32 |
| `get_map_float64(map, key, default)` | Pobiera wartość float64 |
| `get_map_string(map, key, default)` | Pobiera wartość string |

### Dostępne w `src/app/app_helpers.hpp` (convenience wrappers)

| Funkcja | Opis |
|---------|------|
| `get_action_bool(data, key, default)` | Wrapper: parse + get_map_bool |
| `get_action_int32(data, key, default)` | Wrapper: parse + get_map_int32 |
| `get_action_float64(data, key, default)` | Wrapper: parse + get_map_float64 |
| `get_action_string(data, key, default)` | Wrapper: parse + get_map_string |

---

## Typy Danych w USER_ACTION

### Mapowanie typów HTML → Binary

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

### Przykład: Range Slider

```cpp
// Frontend wysyła:
// { "valueAsNumber": 75.0 }

void handle_range_change(app_context_t* ctx, const char* data) {
    double value = get_action_float64(data, "valueAsNumber", 50.0);
    // value = 75.0
}
```

### Przykład: Checkbox

```cpp
// Frontend wysyła:
// { "checked": true }

void handle_checkbox_change(app_context_t* ctx, const char* data) {
    bool checked = get_action_bool(data, "checked", false);
    // checked = true
}
```

---

## Wyjątki: Komunikaty JSON

Tylko dwa typy komunikatów używają JSON:

| Typ | Kod | Uzasadnienie |
|-----|-----|--------------|
| `HELLO` | 0x01 | Wysyłany przed binary mode |
| `LOAD_JS_MODULE` | 0x09 | Zawiera kod JS (niepraktyczne w binary) |

Wszystkie inne komunikaty są **binarne**.

---

## Implementacja Frontend

Plik: [`public/js/binary-client.js`](public/js/binary-client.js)

### Wysyłanie USER_ACTION

```javascript
// Automatyczne typowanie wartości
sendUserAction(componentId, action, data) {
    const writer = new BinaryWriter(256);
    
    // Header
    writer.writeUint8(0x01);  // version
    writer.writeUint8(0x07);  // USER_ACTION
    // ...
    
    // Data map - automatyczna serializacja z typami
    writer.writeUint16(Object.keys(data).length);
    for (const [key, value] of Object.entries(data)) {
        writer.writeString(key);
        this.writeTypedValue(writer, value);  // STRING, FLOAT64, BOOL, INT32
    }
}
```

---

## Checklist dla nowych aplikacji .so

- [ ] Używaj `parse_action_data_binary(data)` do parsowania
- [ ] Używaj `get_map_*()` do ekstrakcji wartości
- [ ] Nie parsuj JSON ręcznie (brak `std::string::find("\"value\"")`)
- [ ] Obsługuj typy numeryczne jako `double` (FLOAT64)
- [ ] Obsługuj checkbox jako `bool`

---

*Pełna specyfikacja protokołu: [binary-protocol.md](binary-protocol.md)*