# Streaming Frontend Framework

Proof of Concept edukacyjnego frameworku webowego z architekturą "streaming frontend".

## Opis

Framework demonstruje alternatywne podejście do budowy aplikacji webowych:
- Serwer HTTP wysyła tylko minimalny bootstrap HTML (~2KB)
- Bootstrap łączy się przez WebSocket
- Komponenty UI są przesyłane dynamicznie przez WebSocket
- Server-driven architecture - serwer kontroluje renderowanie

## Wymagania

### Zależności systemowe
```bash
# Ubuntu/Debian
sudo apt update
sudo apt install -y build-essential libasio-dev libssl-dev libcjson-dev

# Fedora
sudo dnf install -y gcc-c++ make asio-devel openssl-devel cjson-devel
```

### Biblioteki
- **ASIO** - asynchroniczny I/O (header-only)
- **OpenSSL** - SHA-1 i Base64 dla WebSocket handshake
- **cJSON** - parsowanie i generowanie JSON

## Kompilacja

```bash
# Klonuj repozytorium
cd cpp_backend

# Kompiluj
make

# Uruchom
./streaming_server
```

## Użycie

1. Uruchom serwer: `./streaming_server`
2. Otwórz przeglądarkę: `http://localhost:8080`
3. Bootstrap HTML załaduje się automatycznie
4. Połączenie WebSocket zostanie nawiązane
5. Komponenty UI będą przesyłane dynamicznie

## Demo

Projekt zawiera demo aplikacji - prosty licznik:
- Przycisk "Count: 0"
- Kliknięcie zwiększa licznik
- UI aktualizuje się automatycznie

## Architektura

```
Browser                    Server (C++)
   |                          |
   |---- HTTP GET / --------->|
   |<--- bootstrap HTML ------|
   |                          |
   |---- WS connect --------->|
   |<--- HELLO ---------------|
   |<--- LOAD_COMPONENT -----|
   |<--- LOAD_COMPONENT -----|
   |                          |
   |---- USER_ACTION -------->|
   |<--- UPDATE_COMPONENT ----|
```

## Struktura projektu

```
cpp_backend/
├── src/
│   ├── main.cpp              # Punkt wejścia
│   ├── config.hpp            # Konfiguracja
│   ├── http/
│   │   ├── server.hpp/cpp    # HTTP server z ASIO
│   │   ├── request.hpp/cpp   # Parser żądań
│   │   └── response.hpp/cpp  # Generator odpowiedzi
│   ├── ws/
│   │   ├── server.hpp/cpp    # WebSocket server
│   │   ├── frame.hpp/cpp     # Framing
│   │   └── connection.hpp/cpp # Połączenia
│   └── components/
│       ├── registry.hpp/cpp  # Rejestr komponentów
│       └── component.hpp/cpp # Struktura komponentu
├── public/
│   └── bootstrap.html        # Bootstrap HTML + JS client
├── Makefile
└── README.md
```

## Protokół komunikacji

### Typy komunikatów

| Typ | Kierunek | Opis |
|-----|----------|------|
| `HELLO` | Server → Client | Powitanie po połączeniu |
| `LOAD_COMPONENT` | Server → Client | Załaduj komponent do DOM |
| `UPDATE_COMPONENT` | Server → Client | Aktualizuj istniejący komponent |
| `REMOVE_COMPONENT` | Server → Client | Usuń komponent z DOM |
| `USER_ACTION` | Client → Server | Akcja użytkownika (klik, input) |

### Przykłady komunikatów

```json
// HELLO
{"type": "HELLO", "payload": {"sessionId": "abc123", "version": "1.0.0"}}

// LOAD_COMPONENT
{"type": "LOAD_COMPONENT", "payload": {"id": "btn1", "tag": "button", "parentId": "app", "textContent": "Click me", "events": ["click"]}}

// UPDATE_COMPONENT
{"type": "UPDATE_COMPONENT", "payload": {"id": "btn1", "updates": {"textContent": "Count: 1"}}}

// USER_ACTION
{"type": "USER_ACTION", "payload": {"componentId": "btn1", "action": "click", "data": {}}}
```

## Development

### Debug build
```bash
make CXXFLAGS="-g -O0"
./streaming_server
```

### Memory debugging
```bash
valgrind --leak-check=full ./streaming_server
```

## Status implementacji

### Utworzone pliki:
- [x] `src/config.hpp` - Konfiguracja
- [x] `src/http/request.hpp` - Struktura żądania HTTP
- [x] `src/http/request.cpp` - Parser żądań
- [x] `src/http/response.hpp` - Struktura odpowiedzi
- [x] `src/http/response.cpp` - Generator odpowiedzi + WebSocket handshake
- [x] `src/http/server.hpp` - HTTP Server z ASIO
- [x] `src/http/server.cpp` - Implementacja serwera
- [x] `src/ws/frame.hpp` - WebSocket framing

### Do ukończenia:
- [ ] `src/ws/frame.cpp` - Implementacja framing
- [ ] `src/ws/server.hpp` - WebSocket server
- [ ] `src/ws/server.cpp`
- [ ] `src/ws/connection.hpp` - Połączenie WS
- [ ] `src/ws/connection.cpp`
- [ ] `src/components/component.hpp` - Struktura komponentu
- [ ] `src/components/component.cpp`
- [ ] `src/components/registry.hpp` - Rejestr komponentów
- [ ] `src/components/registry.cpp`
- [ ] `src/main.cpp` - Punkt wejścia
- [ ] `public/bootstrap.html` - Bootstrap HTML + klient JS
- [ ] `Makefile` - System budowania

## Licencja

Projekt edukacyjny - MIT License

## Autor

Streaming Frontend Framework - Proof of Concept