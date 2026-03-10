# Context: Streaming Frontend Framework

## Aktualny Stan Projektu
🟢 **Refaktoryzacja ENUM-ów zakończona** - Magiczne liczby zastąpione czytelnymi stałymi.

## Ostatnie Zmiany
- 2026-03-09: **Użycie ENUM-ów dla protokołu binarnego**
  - Plik `src/binary/binary_types.hpp` już zawierał wszystkie potrzebne definicje ENUM-ów
  - Zaktualizowano `src/main.cpp` - dodano `#include "binary/binary_types.hpp"` i użyto ENUM-ów:
    - `MsgType::USER_ACTION` zamiast `0x07`
    - `MsgType::BINARY_MODE_READY` zamiast `0x10`
  - Plik `src/binary/message_builders.hpp` już używał ENUM-ów (brak zmian)
  - **Weryfikacja**: Projekt przebudowany pomyślnie

## Architektura Second-Stage Bootstrap
```
Browser otwiera public/bootstrap-binary.html
→ WS Connect (ws://localhost:8089)
→ HELLO (JSON) { supportsBinary: true }
→ LOAD_JS_MODULE (JSON) { code: "...binary-client.js..." }
→ eval(code) → BinaryReader/Writer dostępne
→ ws.binaryType='arraybuffer'
→ BINARY_MODE_READY (0x10) wysyłane do serwera
→ Serwer inicjalizuje demo (LOAD_COMPONENT binary)
→ Binary mode active
```

## Pliki Zmodyfikowane
- `public/bootstrap-binary.html` - naprawiono URL WebSocket
- `public/js/binary-client.js` - dodano `sendBinaryReady()`
- `src/main.cpp` - obsługa `BINARY_MODE_READY` (0x10)
- `src/generated/binary_client_js.hpp` - zregenerowano

## Następne Kroki
1. Użytkownik otwiera `public/bootstrap-binary.html` w przeglądarce
2. Weryfikacja w konsoli: "Binary mode active, sent BINARY_MODE_READY"
3. Test interakcji z komponentami (counter demo)