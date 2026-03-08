# Context: Streaming Frontend Framework

## Aktualny Stan Projektu
🟢 **Implementacja zakończona** - Backend C++ z ASIO, WebSocket, Component Registry.

## Ostatnie Zmiany
- 2026-03-08: **BUGFIX** - Naprawiony błąd w parsowaniu ramek WebSocket
  - Problem: `frame_parser::frame_size()` nie uwzględniał 4 bajtów masking key
  - Skutek: Desynchronizacja bufora → błędne opcode ramek → brak obsługi USER_ACTION
  - Rozwiązanie: Dodano parametr `masked` do `frame_size()` i przekazywanie flagi `f->mask`
- 2026-03-08: **BUGFIX** - Naprawiony race condition w WebSocket handshake
  - Problem: `connect_handler` był wywoływany przed zakończeniem handshake
  - Rozwiązanie: Dodano `on_handshake_complete()` wołane po ustawieniu `state_ = open`
- 2026-03-08: Implementacja serwera HTTP z ASIO
- 2026-03-08: Implementacja serwera WebSocket (handshake RFC 6455, framing)
- 2026-03-08: Implementacja Component Registry z cJSON
- 2026-03-08: Utworzenie bootstrap HTML z klientem JS
- 2026-03-08: Demo aplikacja - licznik kliknięć

## Aktualny Fokus
Projekt w pełni funkcjonalny. Licznik kliknięć działa poprawnie.

## Następne Kroki
1. Kompilacja: `make`
2. Uruchomienie: `./streaming_server`
3. Test w przeglądarce: http://localhost:8089 (port z config.hpp)