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
│   ├── demo/                 # Demo (counter, echo) - NADAL ISTNIEJE
│   ├── ws/                   # WebSocket
│   ├── binary/               # Binary protocol
│   └── ui/                   # UI elements
```

## Ostatnie Zmiany
- 2026-03-10: Architektura .so - aplikacje jako osobne biblioteki
- `src/demo/` nadal istnieje (zawiera counter_demo, echo_demo)
- `src/apps/default_app.cpp` - domyślna aplikacja

## CLI
```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
```

## Następne Kroki
1. Test: `make && ./streaming_server`
2. Browser: `public/bootstrap-binary.html`