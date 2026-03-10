# Context: Streaming Frontend Framework

## Aktualny Stan
🟢 **Code Debloat zakończony** - projekt oczyszczony z martwego kodu.

## Struktura Projektu
```
cpp_backend/
├── apps/default.so           # Skompilowana aplikacja domyślna
├── lib/libstreaming.so       # Współdzielona biblioteka
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania .so
│   ├── apps/                 # Kod źródłowy aplikacji (default_app.cpp)
│   ├── ws/                   # WebSocket
│   ├── binary/               # Binary protocol (+ user_action.hpp)
│   ├── ui/                   # UI elements
│   └── components/           # Component model (tylko .hpp)
```

## Ostatnie Zmiany
- 2026-03-10: **Code Debloat Część 2**:
  - Usunięto `src/components/component.cpp` (martwy plik)
  - Usunięto debug `std::cout` z `connection.cpp` i `frame.cpp`
  - Usunięto martwe metody `be16toh/be32toh/htobe16/htobe32` z binary_reader/binary_writer
  - Utworzono `src/binary/user_action.hpp` - przeniesiono `UserAction` i `parse_binary_user_action()`
  - Zaktualizowano `main.cpp` - używa nowego `user_action.hpp`
- 2026-03-10: **Code Debloat Część 1**:
  - Usunięto `src/demo/` (6 plików)
  - Oczyszczono `component.cpp/hpp`
  - Usunięto zależność cJSON
- 2026-03-10: Architektura .so - aplikacje jako osobne biblioteki

## CLI
```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
```

## Następne Kroki
1. Test: `./streaming_server`
2. Browser: `public/bootstrap-binary.html`