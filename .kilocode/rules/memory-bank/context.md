# Context: Streaming Frontend Framework

## Aktualny Stan Projektu
🟢 **Usunięto JSON fallback** - Protokół działa wyłącznie w trybie binarnym.

## Ostatnie Zmiany
- 2026-03-10: **Usunięcie kodu JSON fallback z main.cpp**
  - Usunięto `parse_user_action()` - parsowanie JSON USER_ACTION (niepotrzebne, bo USER_ACTION zawsze przychodzi w binary po BINARY_MODE_READY)
  - Usunięto `parse_demo_selection()` - parsowanie JSON SELECT_DEMO (niepotrzebne, demo jest domyślnie "counter")
  - Usunięto `session_binary_mode` - nadmiarowe, wystarczy `session_binary_ready`
  - Usunięto text message handler (`set_message_handler`) - po handshake wszystkie komunikaty są binary
  - Uproszczono `UserAction` struct - usunięto pola `type` i `data` (niepotrzebne w binary mode)
  - **Redukcja**: ~100 linii kodu usuniętych

## Architektura Second-Stage Bootstrap (Uproszczona)
```
Browser otwiera public/bootstrap-binary.html
→ WS Connect (ws://localhost:8089)
→ HELLO (JSON) { supportsBinary: true }
→ LOAD_JS_MODULE (JSON) { code: "...binary-client.js..." }
→ eval(code) → BinaryReader/Writer dostępne
→ ws.binaryType='arraybuffer'
→ BINARY_MODE_READY (0x10) wysyłane do serwera
→ Serwer inicjalizuje demo (LOAD_COMPONENT binary)
→ Wszystkie dalsze komunikaty = BINARY
```

## Co zostało w main.cpp (JSON)
1. `escape_json_string()` - potrzebne do escapowania kodu JS w LOAD_JS_MODULE
2. `build_hello_message()` - HELLO w formacie JSON (klient nie ma jeszcze BinaryReader)
3. `build_load_js_module_message()` - LOAD_JS_MODULE w formacie JSON (klient nie ma jeszcze BinaryReader)

## Co zostało usunięte
1. `parse_user_action()` - JSON parser dla USER_ACTION
2. `parse_demo_selection()` - JSON parser dla SELECT_DEMO
3. Text message handler (`set_message_handler`)
4. `session_binary_mode` - nadmiarowa mapa
5. Branch `if (!binary_mode)` w handlerach

## Pliki Zmodyfikowane
- `src/main.cpp` - usunięto ~100 linii kodu JSON fallback

## Następne Kroki
1. Test serwera: `make run`
2. Otwórz `public/bootstrap-binary.html` w przeglądarce
3. Weryfikacja w konsoli: "Binary mode active" + komponenty renderowane