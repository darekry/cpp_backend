# Context: Streaming Frontend Framework

## Aktualny Stan Projektu
🟢 **Architektura .so** - Projekt zmigrowany do architektury dynamicznie ładowanych aplikacji .so.

## Ostatnie Zmiany
- 2026-03-10: **Migracja do architektury .so**
  - Usunięto `src/demo/` jako osobny moduł - teraz aplikacje są w `src/apps/`
  - Dodano `src/app/` - infrastruktura ładowania aplikacji (app_loader, app_api, cli)
  - Dodano `src/apps/default_app.cpp` - domyślna aplikacja z counter + echo
  - Dodano `lib/libstreaming.so` - wspólna biblioteka dla aplikacji
  - Dodano `apps/default.so` - skompilowana domyślna aplikacja
  - CLI obsługuje `--app <path>` do ładowania różnych aplikacji
  - Per-session state zarządzany przez `app_state_t` (opaque pointer)

## Architektura Aplikacji .so
```
./streaming_server                     # Ładuje ./apps/default.so
./streaming_server --app ./my_app.so   # Ładuje własną aplikację
```

### Przepływ:
```
main.cpp → app_loader.load(path) → dlopen/dlsym
→ g_app->vtable.create_state() (per connection)
→ g_app->vtable.init_ui() (po BINARY_MODE_READY)
→ g_app->vtable.handle_action() (na USER_ACTION)
→ g_app->vtable.destroy_state() (na disconnect)
```

## Nowe Pliki
- `src/app/app_api.h` - C API dla aplikacji (ABI compatibility)
- `src/app/app_helpers.hpp` - C++ helper functions (get_connection, send_element, update_text)
- `src/app/app_loader.hpp/.cpp` - Loader (dlopen/dlsym)
- `src/app/cli.hpp/.cpp` - CLI parsing (--app, --port, --help)
- `src/apps/default_app.cpp` - Domyślna aplikacja z counter + echo demos
- `lib/libstreaming.so` - Wspólna biblioteka (ui, ws, binary, components)
- `apps/default.so` - Skompilowana aplikacja domyślna

## Struktura Katalogów (Po Zmianach)
```
cpp_backend/
├── apps/                      # Skompilowane aplikacje .so
│   └── default.so
├── lib/                       # Współdzielone biblioteki
│   └── libstreaming.so
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania
│   │   ├── app_api.h
│   │   ├── app_helpers.hpp
│   │   ├── app_loader.hpp/.cpp
│   │   └── cli.hpp/.cpp
│   ├── apps/                 # Kod źródłowy aplikacji
│   │   └── default_app.cpp
│   ├── ws/                   # WebSocket (bez zmian)
│   ├── binary/               # Binary protocol (bez zmian)
│   ├── ui/                   # UI elements (bez zmian)
│   └── components/           # Components (bez zmian)
```

## Następne Kroki
1. Test: `make && ./streaming_server`
2. Otwórz `public/bootstrap-binary.html` w przeglądarce
3. Weryfikacja: Counter + Echo demos działają
4. Możliwość tworzenia własnych aplikacji .so