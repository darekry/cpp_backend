# Context: Streaming Frontend Framework

## Aktualny Stan
🟢 **API v1.5 - Fast action routing by numeric_id**

## Struktura Projektu
```
cpp_backend/
├── apps/
│   ├── default.so            # Domyślna aplikacja (counter + echo + UI demo)
│   ├── chat.so               # Aplikacja czatu wielopokojowego
│   └── mars_base.so          # Gra idle/simulation
├── lib/libstreaming.so       # Współdzielona biblioteka
├── benchmark/benchmark.py    # Skrypt benchmark
├── public/js/binary-client.js
├── src/
│   ├── main.cpp              # Serwer (IO thread pool)
│   ├── app/                  # C API, loader, helpers, CLI
│   ├── apps/                 # Modularny build aplikacji
│   ├── ws/                   # WebSocket (basic_connection template)
│   ├── binary/               # Binary protocol
│   ├── ui/                   # UI elements
│   └── components/           # Component model
```

## CLI
```bash
./streaming_server                      # Domyślnie: ./apps/default.so, auto threads
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
./streaming_server --threads 4          # Ręczne ustawienie liczby wątków
./streaming_server --tls                # Włącz TLS/WSS
./streaming_server --cert ./certs/server.crt  # Ścieżka do certyfikatu
./streaming_server --key ./certs/server.key   # Ścieżka do klucza
./streaming_server --help               # Pomoc
```

## Benchmark
- **Lokalizacja**: `benchmark/benchmark.py`
- **Przykładowe użycie**: `python benchmark/benchmark.py --clients 10 --requests 100`
- **Wyniki testu** (5 klientów, 10 requestów): 459.64 req/s, 0.06ms latencja

## Następne Kroki
1. Testowanie aplikacji w przeglądarce: `./streaming_server` → http://localhost:8089
2. Rozbudowa dokumentacji w razie potrzeb