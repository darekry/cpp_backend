# Tech: Streaming Frontend Framework

## Stos Technologiczny

### Backend
| Technologia | Wersja | Przeznaczenie |
|-------------|--------|---------------|
| **C++** | C++17 | Główny język implementacji |
| **ASIO** | standalone | Asynchroniczny I/O |
| **cJSON** | 1.7.x | Parsing/generacja JSON |
| **OpenSSL** | - | SHA1 dla WebSocket handshake |

### Frontend
- Vanilla JavaScript (ES6+)
- WebSocket API
- DOM API

### Build & Tools
- Make, GDB, Valgrind

---

## Konfiguracja Środowiska

### Instalacja Zależności (Ubuntu/Debian)
```bash
sudo apt install build-essential libasio-dev libcjson-dev libssl-dev
```

### Instalacja Zależności (Fedora)
```bash
sudo dnf install gcc-c++ make asio-devel cjson-devel openssl-devel
```

---

## Build System

### Kompilacja
```bash
make            # Build
make clean      # Clean
make run        # Build i uruchom
```

### Debug Build
```bash
make CXXFLAGS="-g -O0"
```

---

## Techniczne Ograniczenia

### Backend
- Brak HTTPS (tylko HTTP)
- Single-threaded event loop (ASIO)
- Brak persystencji (stan w RAM)
- Maksymalna liczba połączeń: ograniczona przez FD_SETSIZE

### Frontend
- Tylko nowoczesne przeglądarki (ES6+)
- Wymagany JavaScript
- Brak code splitting

### Protokół
- Brak kompresji (JSON plain text)
- Brak binary protocol
- Brak wersjonowania

---

## Standardy Kodowania

- Rozszerzenia plików: `.cpp` i `.hpp`
- Style: C++17 z ASIO
- Funkcje: `snake_case()`
- Klasy: `PascalCase`
- Stałe: `UPPER_SNAKE_CASE`
- RAII dla zarządzania zasobami

---

## Debugging

### GDB
```bash
make CXXFLAGS="-g -O0"
gdb ./streaming_server
```

### Valgrind
```bash
valgrind --leak-check=full ./streaming_server
```

---

## Workflow Development

```bash
make                                    # Kompilacja
./streaming_server                      # Uruchomienie (port 8080)
curl http://localhost:8080              # Test HTTP
# Browser: http://localhost:8080        # Test WebSocket