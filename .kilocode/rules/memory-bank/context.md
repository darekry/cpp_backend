# Context: Streaming Frontend Framework

## Aktualny Stan
🟢 **Gra Mars Base Simulator zaimplementowana i gotowa do testów**

## Struktura Projektu
```
cpp_backend/
├── apps/
│   ├── default.so            # Domyślna aplikacja (counter + echo)
│   ├── chat.so               # Aplikacja czatu wielopokojowego
│   └── mars_base.so          # Gra idle/simulation
├── lib/libstreaming.so       # Współdzielona biblioteka
├── benchmark/                # Skrypty do testowania wydajności
│   └── benchmark.py          # Główny skrypt benchmark
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania .so
│   ├── apps/                 # Kod źródłowy aplikacji
│   │   ├── default_app.cpp   # Domyślna aplikacja
│   │   ├── chat_app.cpp      # Aplikacja czatu
│   │   └── mars_base_app.cpp # Gra Mars Base
│   ├── ws/                   # WebSocket
│   ├── binary/               # Binary protocol (+ user_action.hpp)
│   ├── ui/                   # UI elements
│   └── components/           # Component model (tylko .hpp)
```

## Ostatnie Zmiany
- 2026-03-31: **Gra Mars Base Simulator** - ZAIMPLEMENTOWANE:
  - Utworzono `src/apps/mars_base_app.cpp` (~889 linii) - gra idle/simulation
  - Funkcjonalności: 7 struktur, 6 zasobów, tick system (1s), produkcja/zuzużycie, player contributions
  - Architektura: global state (g_base, g_contributions, g_sessions) z `std::shared_mutex`
  - Uruchomienie: `./streaming_server --app ./apps/mars_base.so`
- 2026-03-30: **Naprawa blokującego asio::write() w WebSocket handshake**:
  - Zastąpiono synchroniczny `asio::write()` asynchronicznym `asio::async_write()` z `asio::bind_executor(strand_, ...)`
  - **Problem**: Deadlock przy ~300 jednoczesnych połączeniach
  - **Status**: Serwer obsługuje teraz poprawnie masowe połączenia równoległe
- 2026-03-30: **Architektura Wielowątkowości (IO Thread Pool)** - ZAIMPLEMENTOWANE:
  - IO thread pool z `std::thread::hardware_concurrency()` wątkami
  - `asio::strand` per connection dla thread-safety
  - API version 1.2 z thread-safety helpers
  - Opcja CLI `--threads` / `-t`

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
- **Przykładowe użycie**: `python benchmark/benchmark.py --clients 10 --requests 100`
- **Wyniki testu** (5 klientów, 10 requestów): 459.64 req/s, 0.06ms latencja

## Następne Kroki
1. Testowanie aplikacji Mars Base: `./streaming_server --app ./apps/mars_base.so`
2. Rozbudowa dokumentacji w razie potrzeb