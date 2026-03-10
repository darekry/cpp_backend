# Tech: Streaming Frontend Framework

## Stos Technologiczny

### Backend
| Technologia | Wersja | Przeznaczenie |
|-------------|--------|---------------|
| **C++** | C++17 | Główny język implementacji |
| **ASIO** | standalone | Asynchroniczny I/O |
| **cJSON** | 1.7.x | Parsing/generacja JSON |
| **OpenSSL** | - | SHA1 dla WebSocket handshake |
| **dlfcn** | POSIX | Dynamic loading (.so) - dlopen/dlsym |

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

**Uwaga**: `dlfcn` jest częścią standardowej biblioteki POSIX - nie wymaga instalacji.

---

## Build System

### Kompilacja
```bash
make            # Build server + libstreaming.so + apps/default.so
make clean      # Clean
make run        # Build i uruchom
```

### Debug Build
```bash
make CXXFLAGS="-g -O0"
```

### Build Targets
| Target | Opis |
|--------|------|
| `streaming_server` | Główny serwer (executable) |
| `lib/libstreaming.so` | Współdzielona biblioteka (ui, ws, binary, components) |
| `apps/default.so` | Domyślna aplikacja (counter + echo) |

---

## Architektura .so

### Biblioteka libstreaming.so
Wspólna biblioteka zawierająca:
- `ui::element` - Fluent API dla komponentów UI
- `ui::update` - Aktualizacje komponentów (update_text, update_style)
- `ws::connection` - WebSocket connection
- `binary::BinaryReader/Writer` - Binary protocol
- `components::component` - Component model

### Aplikacje .so
- Linkowane z `-lstreaming`
- Implementują C API (`app_api.h`)
- Ładowane dynamicznie przez `dlopen`
- Ścieżka: `./apps/<name>.so`

### CLI Options
```bash
./streaming_server                      # Domyślnie: ./apps/default.so
./streaming_server --app ./my_app.so    # Własna aplikacja
./streaming_server --port 9000          # Inny port
./streaming_server --help               # Pomoc
```

---

## Techniczne Ograniczenia

### Backend
- Brak HTTPS (tylko HTTP)
- Single-threaded event loop (ASIO)
- Brak persystencji (stan w RAM)
- Maksymalna liczba połączeń: ograniczona przez FD_SETSIZE
- Jedna aplikacja .so na cały serwer

### Frontend
- Tylko nowoczesne przeglądarki (ES6+)
- Wymagany JavaScript
- Brak code splitting

### Protokół
- Binary protocol (second-stage bootstrap)
- Brak kompresji
- Brak wersjonowania (poza API version)

---

## Standardy Kodowania

- Rozszerzenia plików: `.cpp` i `.hpp`
- Style: C++17 z ASIO
- Funkcje: `snake_case()`
- Klasy: `PascalCase`
- Stałe: `UPPER_SNAKE_CASE`
- RAII dla zarządzania zasobami
- C API dla aplikacji .so (`extern "C"`)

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

### Sprawdzenie symboli w .so
```bash
nm -D lib/libstreaming.so | grep <symbol>
nm -D apps/default.so | grep app_
```

---

## Workflow Development

```bash
make                                    # Kompilacja
./streaming_server                      # Uruchomienie (port 8089)
# Browser: public/bootstrap-binary.html # Test WebSocket
```

---

## Nowe Pliki (Architektura .so)

### src/app/
| Plik | Opis |
|------|------|
| `app_api.h` | C API dla aplikacji (ABI compatibility) |
| `app_helpers.hpp` | C++ helper functions (get_connection, send_element, update_text) |
| `app_loader.hpp/.cpp` | Loader (dlopen/dlsym) |
| `cli.hpp/.cpp` | CLI parsing (--app, --port, --help) |

### src/apps/
| Plik | Opis |
|------|------|
| `default_app.cpp` | Domyślna aplikacja z counter + echo |

### Output directories
| Katalog | Opis |
|---------|------|
| `apps/` | Skompilowane aplikacje .so |
| `lib/` | Współdzielone biblioteki |