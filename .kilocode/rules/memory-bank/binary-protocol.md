# Binary Protocol Specification v1.0

## Wersja dokumentu: 1.0
## Data: 2026-03-08

---

## 1. Overview

### 1.1 Cel
Migracja z formatu JSON na binarny protokół dla:
- Redukcji rozmiaru komunikatów (50-80% oszczędności)
- Szybszego parsowania (brak overhead JSON)
- Mniejszego narzutu pamięciowego

### 1.2 Architektura Second-Stage Bootstrap

```
┌──────────────────────────────────────────────────────────────────────────┐
│                    SECOND-STAGE BOOTSTRAP FLOW                           │
├──────────────────────────────────────────────────────────────────────────┤
│                                                                          │
│  1. HTTP GET /                                                           │
│     ┌─────────────────────────────────────────────────────────────────┐  │
│     │ Bootstrap HTML (~500 bytes)                                     │  │
│     │ - Minimal WS connection code (JSON mode only)                   │  │
│     │ - No component rendering logic                                  │  │
│     │ - No binary parsing code                                        │  │
│     └─────────────────────────────────────────────────────────────────┘  │
│                                                                          │
│  2. WebSocket Connect                                                    │
│     ┌─────────────────────────────────────────────────────────────────┐  │
│     │ Client → Server: WS Handshake                                   │  │
│     │ Server → Client: HELLO (JSON) { supportsBinary: true }          │  │
│     └─────────────────────────────────────────────────────────────────┘  │
│                                                                          │
│  3. Second-Stage Bootstrap (JSON mode)                                   │
│     ┌─────────────────────────────────────────────────────────────────┐  │
│     │ Server → Client: LOAD_JS_MODULE (JSON)                          │  │
│     │                    { moduleId: "binary-client",                 │  │
│     │                      code: "...BinaryReader class..." }         │  │
│     │ Client: eval(code) → BinaryReader, BinaryWriter available      │  │
│     │ Client: Switch to binary mode                                   │  │
│     └─────────────────────────────────────────────────────────────────┘  │
│                                                                          │
│  4. Binary Protocol Active                                               │
│     ┌─────────────────────────────────────────────────────────────────┐  │
│     │ All subsequent messages use binary format                       │  │
│     │ Server → Client: LOAD_COMPONENT (binary)                        │  │
│     │ Client → Server: USER_ACTION (binary)                           │  │
│     └─────────────────────────────────────────────────────────────────┘  │
│                                                                          │
└──────────────────────────────────────────────────────────────────────────┘
```

### 1.3 Założenia projektowe
- **Endianness**: Big Endian (Network Byte Order)
- **Wersja protokołu**: 1 bajt (current: 0x01)
- **String encoding**: UTF-8, length-prefixed (uint16)
- **Integer encoding**: Fixed-width dla precyzji, big-endian
- **Extensibility**: Zarezerwowane typy komunikatów i flagi
- **C++ Standard**: C++23 (dla `#embed`)

---

## 2. Frame Structure

### 2.1 Nagłówek ramki (Header)

```
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size │ Field        │ Description                  │
├────────┼──────┼──────────────┼──────────────────────────────┤
│ 0      │ 1    │ version      │ Wersja protokołu (0x01)      │
│ 1      │ 1    │ msg_type     │ Typ komunikatu (patrz 2.2)   │
│ 2      │ 1    │ flags        │ Flagi dodatkowe (patrz 2.3)  │
│ 3      │ 1    │ reserved     │ Zarezerwowane (0x00)         │
│ 4      │ 4    │ payload_len  │ Długość payload (uint32 BE)  │
└─────────────────────────────────────────────────────────────┘

Rozmiar nagłówka: 8 bajtów
```

### 2.2 Typy komunikatów (msg_type)

| Wartość | Nazwa            | Kierunek       | Opis                           |
|---------|------------------|----------------|--------------------------------|
| 0x01    | HELLO            | Server → Client| Powitanie po połączeniu        |
| 0x02    | LOAD_COMPONENT   | Server → Client| Załaduj komponent              |
| 0x03    | UPDATE_COMPONENT | Server → Client| Aktualizuj komponent           |
| 0x04    | REMOVE_COMPONENT | Server → Client| Usuń komponent                 |
| 0x05    | DATA_UPDATE      | Server → Client| Aktualizacja danych            |
| 0x06    | EXECUTE_SCRIPT   | Server → Client| Wykonaj skrypt JS              |
| 0x07    | USER_ACTION      | Client → Server| Akcja użytkownika              |
| 0x08    | ERROR            | Bidirectional  | Komunikat błędu                |
| 0x09    | LOAD_JS_MODULE   | Server → Client| **Załaduj moduł JS**           |
| 0x0A-0x0F| Reserved        | -              | Dla przyszłych typów           |
| 0x10+   | Application      | -              | Typy aplikacji (custom)        |

### 2.3 Flagi (flags)

| Bit | Nazwa       | Opis                                    |
|-----|-------------|-----------------------------------------|
| 0   | COMPRESSED  | Payload skompresowany (gzip/deflate)    |
| 1   | BATCH       | Wiele komunikatów w jednym payload      |
| 2   | ACK_REQ     | Wymagane potwierdzenie (ACK)            |
| 3   | FRAGMENTED  | Fragment większego komunikatu           |
| 4-7 | Reserved    | Dla przyszłych funkcji                  |

---

## 3. Primitive Types

### 3.1 String (length-prefixed)

```
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size     │ Field    │ Description                 │
├────────┼──────────┼──────────┼─────────────────────────────┤
│ 0      │ 2        │ length   │ Długość stringa (uint16 BE) │
│ 2      │ length   │ data     │ Dane UTF-8 (bez null-term)  │
└─────────────────────────────────────────────────────────────┘

Maksymalna długość: 65535 bajtów
Empty string: length = 0x0000 (brak danych)
```

**Przykład**: "Hello"
```
00 05 48 65 6C 6C 6F
│  │  └─────────────┘
│  │  "Hello" (UTF-8)
│  Długość = 5
High byte
```

### 3.2 Integer Types

| Typ     | Rozmiar | Zakres                    | Użycie                    |
|---------|---------|---------------------------|---------------------------|
| uint8   | 1 bajt  | 0 - 255                   | Liczniki, typy            |
| uint16  | 2 bajty | 0 - 65535                 | Długości, porty           |
| uint32  | 4 bajty | 0 - 4294967295            | Długości payload, wartości|
| int32   | 4 bajty | -2147483648 - 2147483647  | Wartości liczbowe         |
| float64 | 8 bajtów| IEEE 754 double           | Wartości zmiennoprzecinkowe|

---

## 4. Composite Types

### 4.1 Array

```
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field     │ Description                 │
├────────┼─────────┼───────────┼─────────────────────────────┤
│ 0      │ 2       │ count     │ Liczba elementów (uint16)   │
│ 2      │ var     │ elements  │ Elementy (zależne od typu)  │
└─────────────────────────────────────────────────────────────┘

Pusta tablica: count = 0x0000 (brak elementów)
```

### 4.2 Map (Object / Key-Value)

```
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field     │ Description                 │
├────────┼─────────┼───────────┼─────────────────────────────┤
│ 0      │ 2       │ count     │ Liczba par (uint16)         │
│ 2      │ var     │ entries   │ Pary key-value              │
└─────────────────────────────────────────────────────────────┘

Każda para:
┌─────────────────────────────────────────────────────────────┐
│ key (string) │ value_type (uint8) │ value (var)             │
└─────────────────────────────────────────────────────────────┘
```

### 4.3 Value Type Enum

| Wartość | Typ       | Opis                    |
|---------|-----------|-------------------------|
| 0x00    | NULL      | Brak wartości           |
| 0x01    | STRING    | String (length-prefixed)|
| 0x02    | INT32     | 32-bit signed integer   |
| 0x03    | FLOAT64   | 64-bit float            |
| 0x04    | BOOL      | Boolean (1 bajt)        |
| 0x05    | ARRAY     | Array of values         |
| 0x06    | MAP       | Nested map              |
| 0x07    | UINT32    | 32-bit unsigned integer |

---

## 5. Message Definitions

### 5.1 HELLO (0x01) - JSON Mode Only

**UWAGA**: Ten komunikat jest wysyłany w formacie JSON, przed przełączeniem na binary.

Server → Client. Wysyłany jako pierwsza wiadomość po nawiązaniu połączenia WebSocket.

```json
{
    "type": "HELLO",
    "payload": {
        "sessionId": "550e8400-e29b-41d4-a716-446655440000",
        "version": "1.0.0",
        "supportsBinary": true
    }
}
```

**Nowe pole `supportsBinary`**: Informuje klienta, że serwer obsługuje protokół binarny i wyśle LOAD_JS_MODULE.

---

### 5.2 LOAD_JS_MODULE (0x09) - JSON Mode Only

**UWAGA**: Ten komunikat jest wysyłany w formacie JSON, przed przełączeniem na binary.

Server → Client. Przesyła kod JavaScript do wykonania przez `eval()`.

```json
{
    "type": "LOAD_JS_MODULE",
    "payload": {
        "moduleId": "binary-client",
        "version": "1.0.0",
        "code": "// BinaryReader class definition...\n// BinaryWriter class definition...\n// Protocol handlers..."
    }
}
```

**Payload fields**:
- `moduleId` (string): Identyfikator modułu (np. "binary-client", "component-renderer")
- `version` (string): Wersja modułu (semver)
- `code` (string): Kod JavaScript do wykonania przez `eval()`

**Klient po odebraniu**:
1. `eval(payload.code)` - wykonuje kod
2. Kod rejestruje klasy `BinaryReader`, `BinaryWriter` w global scope
3. Klient przełącza się na binary mode: `this.ws.binaryType = 'arraybuffer'`
4. Od teraz wszystkie komunikaty są binarne

---

### 5.3 LOAD_COMPONENT (0x02) - Binary Mode

Server → Client. Ładuje nowy komponent do DOM.

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size      │ Field        │ Description             │
├────────┼───────────┼──────────────┼─────────────────────────┤
│ 0      │ string    │ id           │ ID komponentu           │
│ var    │ string    │ tag          │ Tag HTML (div, span...) │
│ var    │ string    │ parent_id    │ ID rodzica (empty=root) │
│ var    │ string[]  │ classes      │ Klasy CSS               │
│ var    │ string    │ text_content │ Treść tekstowa          │
│ var    │ string    │ inner_html   │ Wewnętrzny HTML         │
│ var    │ string    │ style        │ Inline style            │
│ var    │ map       │ attributes   │ Atrybuty HTML           │
│ var    │ string[]  │ events       │ Obsługiwane zdarzenia   │
└─────────────────────────────────────────────────────────────┘
```

**Hex dump przykład**:
```
Nagłówek (8 bajtów):
01 02 00 00 00 00 00 4A    ; version=1, type=LOAD_COMPONENT, len=74

Payload:
00 05 62 74 6E 2D 31       ; id = "btn-1"
00 06 62 75 74 74 6F 6E    ; tag = "button"
00 09 63 6F 6E 74 61 69 6E 65 72  ; parentId = "container"
00 02                       ; classes count = 2
   00 03 62 74 6E          ; "btn"
   00 0B 62 74 6E 2D 70 72 69 6D 61 72 79  ; "btn-primary"
00 08 43 6C 69 63 6B 20 6D 65  ; textContent = "Click me"
00 00                       ; innerHtml = ""
00 00                       ; style = ""
00 01                       ; attributes count = 1
   00 04 74 79 70 65        ; key = "type"
   01                       ; value_type = STRING
   00 06 62 75 74 74 6F 6E  ; value = "button"
00 01                       ; events count = 1
   00 05 63 6C 69 63 6B     ; "click"
```

---

### 5.4 UPDATE_COMPONENT (0x03) - Binary Mode

Server → Client. Aktualizuje istniejący komponent.

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field    │ Description                  │
├────────┼─────────┼──────────┼──────────────────────────────┤
│ 0      │ string  │ id       │ ID komponentu do aktualizacji│
│ var    │ map     │ updates  │ Mapa pól do aktualizacji     │
└─────────────────────────────────────────────────────────────┘
```

**Kody pól w updates** (zamiast pełnych nazw string):

| Kod | Pole           |
|-----|----------------|
| 0x01| textContent    |
| 0x02| innerHtml      |
| 0x03| style          |
| 0x04| classes        |
| 0x05| attributes     |
| 0x06| disabled       |
| 0x07| value          |
| 0x08| checked        |

---

### 5.5 REMOVE_COMPONENT (0x04) - Binary Mode

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field    │ Description                  │
├────────┼─────────┼──────────┼──────────────────────────────┤
│ 0      │ string  │ id       │ ID komponentu do usunięcia   │
└─────────────────────────────────────────────────────────────┘
```

---

### 5.6 DATA_UPDATE (0x05) - Binary Mode

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field    │ Description                  │
├────────┼─────────┼──────────┼──────────────────────────────┤
│ 0      │ string  │ key      │ Klucz danych                 │
│ var    │ uint8   │ val_type │ Typ wartości (patrz 4.3)     │
│ var+1  │ var     │ value    │ Wartość (zależna od typu)    │
└─────────────────────────────────────────────────────────────┘
```

---

### 5.7 EXECUTE_SCRIPT (0x06) - Binary Mode

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field    │ Description                  │
├────────┼─────────┼──────────┼──────────────────────────────┤
│ 0      │ string  │ script   │ Kod JavaScript do wykonania  │
└─────────────────────────────────────────────────────────────┘
```

---

### 5.8 USER_ACTION (0x07) - Binary Mode

Client → Server. Akcja użytkownika.

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field       │ Description               │
├────────┼─────────┼─────────────┼───────────────────────────┤
│ 0      │ string  │ component_id│ ID komponentu             │
│ var    │ string  │ action      │ Typ akcji (click, input...)│
│ var    │ map     │ data        │ Dodatkowe dane            │
└─────────────────────────────────────────────────────────────┘
```

**Predefiniowane typy akcji**:

| Kod | Action   | Opis                    |
|-----|----------|-------------------------|
| 0x01| click    | Kliknięcie              |
| 0x02| input    | Zmiana wartości input   |
| 0x03| change   | Zmiana (select, checkbox)|
| 0x04| focus    | Fokus na elemencie      |
| 0x05| blur     | Utrata focusu           |
| 0x06| submit   | Submit formularza       |
| 0x07| keydown  | Wciśnięcie klawisza     |
| 0x08| keyup    | Puszczenie klawisza     |

---

### 5.9 ERROR (0x08) - Binary Mode

Bidirectional. Komunikat błędu.

```
PAYLOAD:
┌─────────────────────────────────────────────────────────────┐
│ Offset │ Size    │ Field    │ Description                  │
├────────┼─────────┼──────────┼──────────────────────────────┤
│ 0      │ uint16  │ code     │ Kod błędu                    │
│ 2      │ string  │ message  │ Komunikat błędu              │
└─────────────────────────────────────────────────────────────┘
```

**Kody błędów**:

| Kod  | Nazwa               | Opis                         |
|------|---------------------|------------------------------|
| 0x01 | INVALID_MESSAGE     | Nieprawidłowy format         |
| 0x02 | INVALID_TYPE        | Nieznany typ komunikatu      |
| 0x03 | INVALID_PAYLOAD     | Błąd parsowania payload      |
| 0x04 | COMPONENT_NOT_FOUND | Komponent nie istnieje       |
| 0x05 | INVALID_COMPONENT   | Nieprawidłowe dane komponentu|
| 0x06 | UNAUTHORIZED        | Brak autoryzacji             |
| 0x07 | RATE_LIMITED        | Przekroczony limit żądań     |
| 0x08 | INTERNAL_ERROR      | Błąd wewnętrzny serwera      |

---

## 6. Second-Stage Bootstrap Details

### 6.1 Minimal Bootstrap HTML (~500 bytes)

```html
<!DOCTYPE html>
<html lang="pl">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Streaming Frontend</title>
</head>
<body>
    <div id="app"></div>
    <script>
    (function() {
        const ws = new WebSocket('ws://' + location.host + '/ws');
        
        // JSON mode handlers (temporary, before binary switch)
        ws.onmessage = function(event) {
            try {
                const msg = JSON.parse(event.data);
                
                if (msg.type === 'HELLO') {
                    console.log('Connected, session:', msg.payload.sessionId);
                    
                    if (msg.payload.supportsBinary) {
                        console.log('Binary protocol supported, waiting for JS module...');
                    }
                }
                else if (msg.type === 'LOAD_JS_MODULE') {
                    console.log('Loading JS module:', msg.payload.moduleId);
                    
                    // Execute the module code
                    eval(msg.payload.code);
                    
                    // Switch to binary mode
                    ws.binaryType = 'arraybuffer';
                    console.log('Switched to binary mode');
                }
                else {
                    console.warn('Unexpected JSON message:', msg.type);
                }
            }
            catch (e) {
                console.error('Failed to parse message:', e);
            }
        };
        
        ws.onerror = function(err) {
            console.error('WebSocket error:', err);
        };
        
        ws.onclose = function() {
            console.log('WebSocket closed');
        };
    })();
    </script>
</body>
</html>
```

### 6.2 Binary Client JS Module (sent via LOAD_JS_MODULE)

Kod przesyłany przez `LOAD_JS_MODULE` zawiera:

1. **BinaryReader class** - parsowanie komunikatów binarnych
2. **BinaryWriter class** - tworzenie komunikatów binarnych  
3. **ComponentRenderer class** - renderowanie komponentów
4. **Message handlers** - obsługa typów komunikatów
5. **Event handlers** - delegacja zdarzeń DOM

Szacowany rozmiar: ~8-12 KB (minified)

---

## 7. C++23 #embed Usage

### 7.1 Embedding JS code in C++

```cpp
// src/generated/binary_client_js.hpp
// Generated from public/js/binary-client.min.js

#pragma once

#include <span>
#include <cstddef>

namespace streaming {

// C++23 #embed directive
constexpr std::span<const std::byte> binary_client_js = 
    std::span{
#embed "public/js/binary-client.min.js"
    };

// Alternative for compilers without #embed support:
// Use xxd -i to generate header
// xxd -i public/js/binary-client.min.js > src/generated/binary_client_js_data.hpp

} // namespace streaming
```

### 7.2 Sending LOAD_JS_MODULE

```cpp
// In connection handler after HELLO
void send_binary_client_module() {
    // Create JSON message
    std::string json = R"({
        "type": "LOAD_JS_MODULE",
        "payload": {
            "moduleId": "binary-client",
            "version": "1.0.0",
            "code": ")";
    
    // Append the JS code (escaped for JSON)
    std::string js_code = escape_json_string(
        std::string(
            reinterpret_cast<const char*>(binary_client_js.data()),
            binary_client_js.size()
        )
    );
    
    json += js_code;
    json += R"("
        }
    })";
    
    // Send as text frame (JSON mode)
    send_text_frame(json);
}
```

### 7.3 Build system integration

```makefile
# Makefile

# Generate binary_client_js.hpp from JS file
src/generated/binary_client_js.hpp: public/js/binary-client.min.js
	@mkdir -p src/generated
	xxd -i $< > $@.tmp
	sed 's/unsigned char/constexpr unsigned char/' $@.tmp > $@
	rm $@.tmp

# Alternative using C++23 #embed (GCC 14+, Clang 19+)
# No generation needed, #embed works directly

# Build with C++23
CXXFLAGS += -std=c++23

# Dependencies
src/main.o: src/generated/binary_client_js.hpp
```

---

## 8. JavaScript BinaryReader/Writer API

### 8.1 BinaryReader Class

```javascript
class BinaryReader {
    constructor(buffer) {
        this.view = new DataView(buffer);
        this.offset = 0;
    }
    
    // Primitives
    readUint8() {
        return this.view.getUint8(this.offset++);
    }
    
    readUint16() {
        const val = this.view.getUint16(this.offset, false); // BE
        this.offset += 2;
        return val;
    }
    
    readUint32() {
        const val = this.view.getUint32(this.offset, false);
        this.offset += 4;
        return val;
    }
    
    readInt32() {
        const val = this.view.getInt32(this.offset, false);
        this.offset += 4;
        return val;
    }
    
    readFloat64() {
        const val = this.view.getFloat64(this.offset, false);
        this.offset += 8;
        return val;
    }
    
    // String (length-prefixed, uint16)
    readString() {
        const len = this.readUint16();
        if (len === 0) return '';
        const str = new TextDecoder('utf-8').decode(
            new Uint8Array(this.view.buffer, this.offset, len)
        );
        this.offset += len;
        return str;
    }
    
    // String array
    readStringArray() {
        const count = this.readUint16();
        const arr = [];
        for (let i = 0; i < count; i++) {
            arr.push(this.readString());
        }
        return arr;
    }
    
    // Map (key-value)
    readMap() {
        const count = this.readUint16();
        const map = {};
        for (let i = 0; i < count; i++) {
            const key = this.readString();
            const valueType = this.readUint8();
            map[key] = this.readValue(valueType);
        }
        return map;
    }
    
    // Value by type
    readValue(type) {
        switch (type) {
            case 0x00: return null;
            case 0x01: return this.readString();
            case 0x02: return this.readInt32();
            case 0x03: return this.readFloat64();
            case 0x04: return this.readUint8() !== 0;
            case 0x05: return this.readArray();
            case 0x06: return this.readMap();
            case 0x07: return this.readUint32();
            default: throw new Error(`Unknown value type: ${type}`);
        }
    }
    
    readArray() {
        const count = this.readUint16();
        const arr = [];
        for (let i = 0; i < count; i++) {
            const type = this.readUint8();
            arr.push(this.readValue(type));
        }
        return arr;
    }
    
    // Header
    readHeader() {
        return {
            version: this.readUint8(),
            msgType: this.readUint8(),
            flags: this.readUint8(),
            reserved: this.readUint8(),
            payloadLen: this.readUint32()
        };
    }
}
```

### 8.2 BinaryWriter Class

```javascript
class BinaryWriter {
    constructor(initialSize = 1024) {
        this.buffer = new ArrayBuffer(initialSize);
        this.view = new DataView(this.buffer);
        this.offset = 0;
    }
    
    ensureCapacity(bytes) {
        if (this.offset + bytes > this.buffer.byteLength) {
            const newBuffer = new ArrayBuffer(this.buffer.byteLength * 2);
            new Uint8Array(newBuffer).set(new Uint8Array(this.buffer));
            this.buffer = newBuffer;
            this.view = new DataView(this.buffer);
        }
    }
    
    writeUint8(val) {
        this.ensureCapacity(1);
        this.view.setUint8(this.offset++, val);
    }
    
    writeUint16(val) {
        this.ensureCapacity(2);
        this.view.setUint16(this.offset, val, false); // BE
        this.offset += 2;
    }
    
    writeUint32(val) {
        this.ensureCapacity(4);
        this.view.setUint32(this.offset, val, false);
        this.offset += 4;
    }
    
    writeInt32(val) {
        this.ensureCapacity(4);
        this.view.setInt32(this.offset, val, false);
        this.offset += 4;
    }
    
    writeString(str) {
        const encoder = new TextEncoder();
        const bytes = encoder.encode(str);
        this.writeUint16(bytes.length);
        this.ensureCapacity(bytes.length);
        new Uint8Array(this.buffer).set(bytes, this.offset);
        this.offset += bytes.length;
    }
    
    writeStringArray(arr) {
        this.writeUint16(arr.length);
        for (const str of arr) {
            this.writeString(str);
        }
    }
    
    writeMap(map) {
        const keys = Object.keys(map);
        this.writeUint16(keys.length);
        for (const key of keys) {
            this.writeString(key);
            this.writeValue(map[key]);
        }
    }
    
    writeValue(val) {
        if (val === null) {
            this.writeUint8(0x00);
        } else if (typeof val === 'string') {
            this.writeUint8(0x01);
            this.writeString(val);
        } else if (typeof val === 'number') {
            if (Number.isInteger(val)) {
                this.writeUint8(0x02);
                this.writeInt32(val);
            } else {
                this.writeUint8(0x03);
                this.view.setFloat64(this.offset, val, false);
                this.offset += 8;
            }
        } else if (typeof val === 'boolean') {
            this.writeUint8(0x04);
            this.writeUint8(val ? 1 : 0);
        } else if (Array.isArray(val)) {
            this.writeUint8(0x05);
            this.writeArray(val);
        } else if (typeof val === 'object') {
            this.writeUint8(0x06);
            this.writeMap(val);
        }
    }
    
    writeArray(arr) {
        this.writeUint16(arr.length);
        for (const item of arr) {
            this.writeValue(item);
        }
    }
    
    // Header
    writeHeader(msgType, payloadLen, flags = 0) {
        this.writeUint8(0x01);  // version
        this.writeUint8(msgType);
        this.writeUint8(flags);
        this.writeUint8(0x00);  // reserved
        this.writeUint32(payloadLen);
    }
    
    getBuffer() {
        return this.buffer.slice(0, this.offset);
    }
}
```

---

## 9. Protocol Switch Sequence

### 9.1 Complete Flow

```
┌──────────────────────────────────────────────────────────────────────────┐
│ Client                                           Server                  │
├──────────────────────────────────────────────────────────────────────────┤
│                                                                          │
│  HTTP GET /                                                           │   │
│ ──────────────────────────────────────────────────────────────────────> │   │
│                                                                          │
│  <─ 200 OK (bootstrap HTML ~500 bytes)                               ── │   │
│                                                                          │
│  [Client executes HTML, connects WS]                                    │
│                                                                          │
│  WebSocket Upgrade Request                                            │   │
│ ──────────────────────────────────────────────────────────────────────> │   │
│                                                                          │
│  <─ 101 Switching Protocols                                          ── │   │
│                                                                          │
│  [WebSocket connection established, JSON mode active]                   │
│                                                                          │
│  <─ {"type":"HELLO","payload":{...,"supportsBinary":true}}           ── │   │
│                                                                          │
│  [Client sees supportsBinary=true, waits for module]                   │
│                                                                          │
│  <─ {"type":"LOAD_JS_MODULE","payload":{"code":"..."}}               ── │   │
│                                                                          │
│  [Client: eval(code), ws.binaryType='arraybuffer']                     │
│                                                                          │
│  [=== BINARY MODE ACTIVE ===]                                          │
│                                                                          │
│  <─ [Binary: LOAD_COMPONENT]                                         ── │   │
│                                                                          │
│  <─ [Binary: LOAD_COMPONENT]                                         ── │   │
│                                                                          │
│  ── [Binary: USER_ACTION]                                             > │   │
│                                                                          │
│  <─ [Binary: UPDATE_COMPONENT]                                       ── │   │
│                                                                          │
└──────────────────────────────────────────────────────────────────────────┘
```

### 9.2 Error Handling

Jeśli `LOAD_JS_MODULE` się nie powiedzie (np. błąd eval):

1. Client wysyła ERROR w formacie JSON (nie może przełączyć na binary)
2. Server może kontynuować w trybie JSON (fallback)
3. Lub zamknąć połączenie

---

## 10. Comparison: JSON vs Binary

### 10.1 Payload Size Comparison

| Typ komunikatu    | JSON (bajty) | Binary (bajty) | Redukcja |
|-------------------|--------------|----------------|----------|
| HELLO             | ~120         | N/A (JSON)     | N/A      |
| LOAD_JS_MODULE    | ~12KB        | N/A (JSON)     | N/A      |
| LOAD_COMPONENT    | ~230         | 82             | 65%      |
| UPDATE_COMPONENT  | ~120         | 38             | 68%      |
| REMOVE_COMPONENT  | ~50          | 13             | 74%      |
| DATA_UPDATE       | ~45          | 18             | 60%      |
| USER_ACTION       | ~94          | 21             | 78%      |
| ERROR             | ~80          | 34             | 58%      |

**Średnia redukcja dla komunikatów binarnych: ~65%**

### 10.2 Bootstrap Size Comparison

| Podejście           | Rozmiar bootstrap | JS runtime |
|---------------------|-------------------|------------|
| Tradycyjny JSON     | ~3KB HTML + JS    | W HTML     |
| Second-stage binary | ~500B HTML        | Z serwera  |

**Korzyści**:
- Bootstrap HTML jest ~6x mniejszy
- JS jest przesyłany tylko raz (cacheable per version)
- Binary protokół redukuje ruch o 65%

---

## 11. Future Extensions

### 11.1 Zarezerwowane miejsce
- Typy komunikatów 0x0A-0x0F dla przyszłych typów
- Flagi bity 4-7
- Reserved bajt w nagłówku

### 11.2 Potencjalne rozszerzenia
- **COMPONENT_BATCH** (0x0A): Wiele komponentów w jednym komunikacie
- **PING/PONG** (0x0B-0x0C): Keep-alive
- **ACK** (0x0D): Potwierdzenie odbioru
- **COMPRESSION**: Flag COMPRESSED z gzip/deflate

---

## 12. Implementation Checklist

### Backend (C++23)
- [ ] BinaryReader class
- [ ] BinaryWriter class
- [ ] Message serialization dla każdego typu binarnego
- [ ] Message deserialization dla każdego typu binarnego
- [ ] `#embed` integration dla JS module
- [ ] JSON fallback support
- [ ] Unit tests

### Frontend (JavaScript)
- [ ] BinaryReader class (in module)
- [ ] BinaryWriter class (in module)
- [ ] ComponentRenderer class (in module)
- [ ] Protocol handlers (in module)
- [ ] Event delegation (in module)
- [ ] Integration tests

### Protocol Switch
- [ ] HELLO with supportsBinary flag
- [ ] LOAD_JS_MODULE JSON message
- [ ] Client eval and binary switch
- [ ] Error handling for failed switch

---

*Document generated: 2026-03-08*
*Author: Kilo Code Architect*