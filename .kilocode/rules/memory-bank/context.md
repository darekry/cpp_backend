# Context: Streaming Frontend Framework

## Aktualny Stan
🟢 **API v1.5 - Fast action routing by numeric_id**

## Ostatnie Zmiany
- 2026-04-02: **Refaktoryzacja Faza 1 - ZAKOŃCZONA**:
  - **P-1**: Unifikacja connection/ssl_connection przez szablon `basic_connection<SocketType, ServerType>` - redukcja ~2200 linii
  - **P-2**: Unifikacja setup_tls/non_tls_server przez szablon `setup_server_handlers<ConnectionType>()` - redukcja ~95 linii
  - Nowy plik: `src/ws/basic_connection.hpp` - template unifikujący TLS/non-TLS
  - Zaktualizowane: `src/ws/connection.hpp`, `src/ws/ssl_connection.hpp` (teraz typedef)
  - Zaktualizowany: `src/main.cpp` (szablon setup_server_handlers)
- 2026-04-01: **Modularny build system dla aplikacji .so** - ZAIMPLEMENTOWANE:
  - Nowa struktura `src/apps/` z podkatalogami dla każdej aplikacji
  - Każda aplikacja ma własny Makefile z targetami `all` i `clean`
  - Agregujący `src/apps/Makefile` deleguje do podkatalogów
  - Cel: ułatwienie kompilacji bardziej złożonych przykładów
- 2026-04-01: **API v1.5 - Fast action routing by numeric_id** - ZAIMPLEMENTOWANE:
  - Usunięto `component_id` (string) z komunikacji USER_ACTION
  - Nowy format USER_ACTION: `[numeric_id (uint32)] [action (uint8)] [data (map)]`
  - Nowa sygnatura `app_handle_action(ctx, state, numeric_id, action, data)`
  - Metoda `.numeric_id()` w `ui::element` dla przypisania ID komponentu
  - Szybki routing akcji przez `switch(numeric_id)` zamiast `strcmp()`
  - Zaktualizowane aplikacje: `default_app.cpp`, `chat_app.cpp`, `mars_base_app.cpp`
  - **Zasada**: Wszystkie komponenty interaktywne muszą mieć przypisany `numeric_id`

## Struktura Projektu
```
cpp_backend/
├── apps/
│   ├── default.so            # Domyślna aplikacja (counter + echo + new UI demo)
│   ├── chat.so               # Aplikacja czatu wielopokojowego
│   └── mars_base.so          # Gra idle/simulation
├── lib/libstreaming.so       # Współdzielona biblioteka
├── benchmark/                # Skrypty do testowania wydajności
│   └── benchmark.py          # Główny skrypt benchmark
├── public/js/
│   └── binary-client.js      # Klient JS (BinaryReader, BinaryWriter, DataBinding)
├── src/
│   ├── main.cpp              # Serwer (używa app_loader)
│   ├── app/                  # Infrastruktura ładowania .so
│   ├── apps/                 # Modularny build system aplikacji
│   │   ├── Makefile          # Agregujący (wywołuje podkatalogi)
│   │   ├── default/          # Domyślna aplikacja
│   │   │   ├── Makefile
│   │   │   └── default_app.cpp
│   │   ├── chat/             # Aplikacja czatu
│   │   │   ├── Makefile
│   │   │   └── chat_app.cpp
│   │   └── mars_base/        # Gra Mars Base
│   │       ├── Makefile
│   │       └── mars_base_app.cpp
│   ├── ws/                   # WebSocket
│   │   ├── basic_connection.hpp  # Template: unifikacja TLS/non-TLS
│   │   ├── connection.hpp    # Typedef: basic_connection<TcpSocket, server>
│   │   ├── ssl_connection.hpp # Typedef: basic_connection<SslSocket, ssl_server>
│   │   ├── server.hpp/cpp    # Non-TLS server
│   │   ├── ssl_server.hpp/cpp # TLS server
│   │   └── frame.hpp/cpp     # WS framing
│   ├── binary/               # Binary protocol (+ user_action.hpp)
│   ├── ui/                   # UI elements
│   └── components/           # Component model (tylko .hpp)
```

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
1. Testowanie aplikacji w przeglądarce: `./streaming_server` → http://localhost:8089
2. Rozbudowa dokumentacji w razie potrzeb