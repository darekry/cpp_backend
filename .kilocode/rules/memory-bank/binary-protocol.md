# Binary Protocol Specification v1.0

## Wersja: 1.2 (API v1.5 - numeric_id)
## Data: 2026-04-02

---

## 1. Overview

### Cel
Migracja z formatu JSON na binarny protokół dla:
- Redukcji rozmiaru komunikatów (50-80% oszczędności)
- Szybszego parsowania (brak overhead JSON)

### Second-Stage Bootstrap
1. **HTTP GET /** → Bootstrap HTML (~500 bytes, JSON mode only)
2. **WS Connect** → Server: HELLO (JSON, supportsBinary:true)
3. **LOAD_JS_MODULE** (JSON) → Client: eval(code), switch to binary mode
4. **Binary Protocol Active** → Wszystkie kolejne komunikaty są binarne

### Założenia projektowe
- **Endianness**: Big Endian (Network Byte Order)
- **Wersja protokołu**: 1 bajt (current: 0x01)
- **String encoding**: UTF-8, length-prefixed (uint16)

---

## 2. Frame Structure

### Nagłówek ramki (8 bajtów)

| Offset | Size | Field       | Description              |
|--------|------|-------------|--------------------------|
| 0      | 1    | version     | Wersja protokołu (0x01)  |
| 1      | 1    | msg_type    | Typ komunikatu           |
| 2      | 1    | flags       | Flagi dodatkowe          |
| 3      | 1    | reserved    | Zarezerwowane (0x00)     |
| 4      | 4    | payload_len | Długość payload (uint32) |

### Typy komunikatów (msg_type)

| Wartość | Nazwa            | Kierunek       | Opis                    |
|---------|------------------|----------------|-------------------------|
| 0x01    | HELLO            | Server → Client| Powitanie (JSON)        |
| 0x02    | LOAD_COMPONENT   | Server → Client| Załaduj komponent       |
| 0x03    | UPDATE_COMPONENT | Server → Client| Aktualizuj komponent    |
| 0x04    | REMOVE_COMPONENT | Server → Client| Usuń komponent          |
| 0x05    | DATA_UPDATE      | Server → Client| Aktualizacja danych     |
| 0x06    | EXECUTE_SCRIPT   | Server → Client| Wykonaj skrypt JS       |
| 0x07    | USER_ACTION      | Client → Server| Akcja użytkownika       |
| 0x08    | ERROR            | Bidirectional  | Komunikat błędu         |
| 0x09    | LOAD_JS_MODULE   | Server → Client| Załaduj moduł JS (JSON) |

### Flagi

| Bit | Nazwa      | Opis                               |
|-----|------------|------------------------------------|
| 0   | COMPRESSED | Payload skompresowany              |
| 1   | BATCH      | Wiele komunikatów w jednym payload |
| 2   | ACK_REQ    | Wymagane potwierdzenie             |
| 3   | FRAGMENTED | Fragment więksego komunikatu       |

---

## 3. Primitive Types

| Typ     | Rozmiar | Użycie                    |
|---------|---------|---------------------------|
| uint8   | 1 bajt  | Liczniki, typy            |
| uint16  | 2 bajty | Długości, porty           |
| uint32  | 4 bajty | Długości payload          |
| int32   | 4 bajty | Wartości liczbowe         |
| float64 | 8 bajtów| Wartości zmiennoprzecinkowe|

### String (length-prefixed)
- 2 bajty: długość (uint16 BE)
- N bajtów: dane UTF-8 (bez null-terminator)

---

## 4. Composite Types

### Array
- 2 bajty: count (uint16)
- N elementów

### Map (Key-Value)
- 2 bajty: count (uint16)
- Pary: key (string) + value_type (uint8) + value

### Value Type Enum

| Wartość | Typ      |
|---------|----------|
| 0x00    | NULL     |
| 0x01    | STRING   |
| 0x02    | INT32    |
| 0x03    | FLOAT64  |
| 0x04    | BOOL     |
| 0x05    | ARRAY    |
| 0x06    | MAP      |
| 0x07    | UINT32   |

---

## 5. Message Payloads

### HELLO (0x01) - JSON Only
```json
{
    "type": "HELLO",
    "payload": {
        "sessionId": "uuid",
        "version": "1.0.0",
        "supportsBinary": true
    }
}
```

### LOAD_JS_MODULE (0x09) - JSON Only
```json
{
    "type": "LOAD_JS_MODULE",
    "payload": {
        "moduleId": "binary-client",
        "version": "1.0.0",
        "code": "// BinaryReader, BinaryWriter, handlers..."
    }
}
```

### LOAD_COMPONENT (0x02) - Binary
| Pole         | Typ      |
|--------------|----------|
| id           | string   |
| tag          | string   |
| parent_id    | string   |
| classes      | string[] |
| text_content | string   |
| inner_html   | string   |
| style        | string   |
| attributes   | map      |
| events       | string[] |

### UPDATE_COMPONENT (0x03) - Binary
| Pole    | Typ   |
|---------|-------|
| id      | string|
| updates | map   |

**Kody pól w updates:**

| Kod | Pole        |
|-----|-------------|
| 0x01| textContent |
| 0x02| innerHtml   |
| 0x03| style       |
| 0x04| classes     |
| 0x05| attributes  |
| 0x06| disabled    |
| 0x07| value       |
| 0x08| checked     |

### USER_ACTION (0x07) - Binary
| Pole         | Typ   |
|--------------|-------|
| numeric_id   | uint32|
| action       | uint8 |
| data         | map   |

**API v1.5:** `numeric_id` (uint32) zastępuje `component_id` (string) dla szybszego routingu akcji przez `switch(numeric_id)` zamiast `strcmp()`.

**Typy akcji (ActionCode):** click (0x01), input (0x02), change (0x03), focus (0x04), blur (0x05), submit (0x06), keydown (0x07), keyup (0x08)

### ERROR (0x08) - Binary
| Pole    | Typ    |
|---------|--------|
| code    | uint16 |
| message | string |

**Kody błędów:** INVALID_MESSAGE (0x01), INVALID_TYPE (0x02), INVALID_PAYLOAD (0x03), COMPONENT_NOT_FOUND (0x04), INTERNAL_ERROR (0x08)

---

## 6. JSON vs Binary Comparison

| Typ komunikatu    | JSON | Binary | Redukcja |
|-------------------|------|--------|----------|
| LOAD_COMPONENT    | ~230 | 82     | 65%      |
| UPDATE_COMPONENT  | ~120 | 38     | 68%      |
| REMOVE_COMPONENT  | ~50  | 13     | 74%      |
| USER_ACTION       | ~94  | 21     | 78%      |

**Średnia redukcja: ~65%**

---

## 7. Implementacja

### Backend (C++)
- `src/binary/binary_reader.hpp/cpp` - BinaryReader class
- `src/binary/binary_writer.hpp/cpp` - BinaryWriter class
- `src/binary/message_builders.hpp` - Message builders

### Frontend (JS)
- `public/js/binary-client.js` - BinaryReader, BinaryWriter, ComponentRenderer

---

*Pełna implementacja w: `src/binary/`, `public/js/binary-client.js`*