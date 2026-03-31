# Context: Streaming Frontend Framework

## Aktualny Stan
🟢 **Gra Mars Base Simulator zaimplementowana i gotowa do testów**

## Struktura Projektu
```
cpp_backend/
├── apps/
│   ├── default.so            # Domyślna aplikacja (counter + echo)
│   ├── chat.so               # Aplikacja czatu wielopokojowego
│   └── mars_base.so          # Gra idle/simulation (NOWE)
├── lib/libstreaming.so       # Współdzielona biblioteka
├── benchmark/                # Skrypty do testowania wydajności
│   └── benchmark.py          # Główny skrypt benchmark
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania .so
│   ├── apps/                 # Kod źródłowy aplikacji
│   │   ├── default_app.cpp   # Domyślna aplikacja
│   │   ├── chat_app.cpp      # Aplikacja czatu
│   │   └── mars_base_app.cpp # Gra Mars Base (NOWE)
│   ├── ws/                   # WebSocket
│   ├── binary/               # Binary protocol (+ user_action.hpp)
│   ├── ui/                   # UI elements
│   └── components/           # Component model (tylko .hpp)
```

## Ostatnie Zmiany
- 2026-03-31: **Gra Mars Base Simulator** - ZAIMPLEMENTOWANE:
  - Utworzono `src/apps/mars_base_app.cpp` (~889 linii) - gra idle/simulation
  - Dodano target `apps/mars_base.so` w Makefile
  - Funkcjonalności: 7 struktur, 6 zasobów, tick system (1s), produkcja/zuzużycie, player contributions
  - Architektura: global state (g_base, g_contributions, g_sessions) z `std::shared_mutex`
  - Tick system: `std::thread` z `sleep_for(1s)` dla produkcji zasobów
  - UI: Resource Dashboard, Build Panel, Base Grid (10x6), Event Log, Player List
  - Uruchomienie: `./streaming_server --app ./apps/mars_base.so`
- 2026-03-30: **Naprawa blokującego asio::write() w WebSocket handshake**:
  - Zaktualizowano `src/ws/connection.cpp` - zastąpiono synchroniczny `asio::write()` asynchronicznym `asio::async_write()` z callbackiem
  - Zaktualizowano `src/ws/connection.hpp` - zmieniono `perform_handshake()` na `perform_handshake_async()`
  - **Problem**: Blokujący `asio::write()` wewnątrz asynchronicznego handlera powodował deadlock przy ~300 jednoczesnych połączeniach
  - **Rozwiązanie**: Użyto `asio::async_write()` z `asio::bind_executor(strand_, ...)` dla thread-safety
  - **Status**: Serwer obsługuje teraz poprawnie masowe połączenia równoległe
- 2026-03-30: **Architektura Wielowątkowości (IO Thread Pool)** - ZAIMPLEMENTOWANE:
  - Utworzono `.kilocode/rules/memory-bank/multithreading-architecture.md` - dokumentacja architektury
  - Zaktualizowano `src/main.cpp` - IO thread pool, thread-safe session state z `std::shared_mutex`
  - Zaktualizowano `src/ws/connection.hpp/cpp` - dodano `asio::strand` per connection (z `asio::make_strand()`)
  - Zaktualizowano `src/ws/server.hpp/cpp` - `std::shared_mutex` dla connections_, thread-safe broadcast
  - Zaktualizowano `src/app/app_api.h` - API version 1.2, thread-safety helpers
  - Zaktualizowano `src/app/cli.hpp/cpp` - dodano opcję `--threads` / `-t`
  - Zaktualizowano `src/apps/chat_app.cpp` - mutex dla g_rooms, g_sessions
  - **NAPRAWIONO KRYTYCZNY BUG**: W `connection.cpp` konstruktor używał `socket_.get_executor()` po `std::move(socket)` - undefined behavior. Rozwiązanie: użyć `socket.get_executor()` (przed move) i `asio::make_strand()`.
  - **Status**: Serwer działa poprawnie z `--threads 1` i `--threads 4`
- 2026-03-20: **Migracja ActionCode z string na uint8_t**:
  - Zaktualizowano `src/app/app_api.h` - dodano `app_action_t` enum, API version 1.1
  - Zaktualizowano `src/binary/user_action.hpp` - `UserAction.action` jako `ActionCode`
  - Zaktualizowano `src/main.cpp` - przekazuje `uint8_t action` do `handle_action()`
  - Zaktualizowano `public/js/binary-client.js` - `sendUserAction()` używa `writeUint8(actionCode)`
  - Zgodnie z specyfikacją binary-protocol.md: click (0x01), input (0x02), change (0x03), etc.
- 2026-03-11: **Aktualizacja Memory Bank**:
  - Utworzono `data-binding.md` - dokumentacja mechanizmu data binding
  - Usunięto `chat-app-design.md` - stary dokument projektowy (aplikacja już zaimplementowana)
- 2026-03-11: **Aplikacja Czat Wielopokojowy**:
  - Utworzono `src/apps/chat_app.cpp` - aplikacja z 5 pokojami, nickami, wiadomościami RT
  - Dodano target `apps/chat.so` w Makefile
  - Funkcjonalności: ekran logowania, lista pokoi, wiadomości w czasie rzeczywistym, broadcast
  - Architektura: global state (g_rooms, g_sessions), per-session state (chat_state)
  - Uruchomienie: `./streaming_server --app ./apps/chat.so`
- 2026-03-11: **Optymalizacja C++ (audyt wydajności)**:
  - Podniesienie standardu C++17 → C++23
  - Dodanie LTO (Link Time Optimization) dla executable
  - Rozdzielenie flag: PIC tylko dla bibliotek .so, LTO tylko dla executable
  - `std::string_view` zamiast `const std::string&` w parametrach
  - `constexpr` dla stałych compile-time (PROTOCOL_VERSION)
  - `noexcept` dla metod które nie rzucają wyjątków
  - **Wynik: 21 000 req/s (45x wzrost z ~460 req/s)**
- 2026-03-11: **Minifikacja JS**:
  - Utworzono `scripts/minify.js` - skrypt minifikacji z użyciem Bun
  - Dodano target `minify` w Makefile
  - Zmieniono ścieżkę w `main.cpp` na `public/js/min/binary-client.min.js`
  - Redukcja rozmiaru: 24 907 → 11 823 bajtów (52.6%)
- 2026-03-10: **Benchmark**:
  - Utworzono `benchmark/benchmark.py` - skrypt do testowania wydajności
  - Naprawiono race condition w `connection.cpp` (write queue dla ASIO)
  - Wyniki: ~460 req/s, 0.06ms latencja (5 klientów)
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
./streaming_server                      # Domyślnie: ./apps/default.so, auto threads
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
./streaming_server --threads 4          # Ręczne ustawienie liczby wątków
./streaming_server --help               # Pomoc
```

## Benchmark
- **Lokalizacja**: `benchmark/benchmark.py`
- **Funkcjonalności**: testowanie równoległych sesji, requestów/s, latencji, stress test
- **Przykładowe użycie**: `python benchmark/benchmark.py --clients 10 --requests 100`
- **Wyniki testu** (5 klientów, 10 requestów): 459.64 req/s, 0.06ms latencja

## Następne Kroki
1. Testowanie aplikacji czatu: `./streaming_server --app ./apps/chat.so`
2. Rozbudowa dokumentacji w razie potrzeb