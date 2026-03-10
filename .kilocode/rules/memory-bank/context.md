# Context: Streaming Frontend Framework

## Aktualny Stan
🟢 **Architektura .so** - Projekt używa dynamicznie ładowanych aplikacji .so.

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
│   ├── binary/               # Binary protocol
│   ├── ui/                   # UI elements
│   └── components/           # Component model
```

## Ostatnie Zmiany
- 2026-03-10: **Code Debloat** - usunięto `src/demo/` (6 plików), oczyszczono `component.cpp/hpp`, usunięto zależność cJSON
- 2026-03-10: Architektura .so - aplikacje jako osobne biblioteki
- `src/apps/default_app.cpp` - domyślna aplikacja (counter + echo)

## CLI
```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
```

## Następne Kroki
1. Test: `make && ./streaming_server`
2. Browser: `public/bootstrap-binary.html`