# Architektura Wielowątkowości: IO Thread Pool

## Wersja: 1.0
## Data: 2026-03-30

---

## 1. Overview

### Cel
Migracja z single-threaded event loop na **IO Thread Pool** dla:
- Zwiększenia przepustowości serwera (obsługa wielu połączeń równolegle)
- Wykorzystania wielordzeniowych procesorów
- Zachowania thread-safety dla aplikacji .so

### Podejście
**IO Thread Pool z ASIO strand per connection** - standardowy wzorzec dla serwerów ASIO.

---

## 2. Diagram Architektury

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                         STREAMING SERVER (main.cpp)                         │
├─────────────────────────────────────────────────────────────────────────────┤
│  ┌─────────────────────────────────────────────────────────────────────┐    │
│  │                     IO THREAD POOL (N threads)                      │    │
│  │  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐              │    │
│  │  │ Thread 1 │ │ Thread 2 │ │ Thread 3 │ │ Thread N │              │    │
│  │  │ io_context.run() │ │ io_context.run() │ │ ...    │              │    │
│  │  └──────────┘ └──────────┘ └──────────┘ └──────────┘              │    │
│  └─────────────────────────────────────────────────────────────────────┘    │
│                                    │                                        │
│                                    ▼                                        │
│  ┌─────────────────────────────────────────────────────────────────────┐    │
│  │                     STRAND PER CONNECTION                           │    │
│  │  ┌──────────────┐ ┌──────────────┐ ┌──────────────┐               │    │
│  │  │ Connection 1 │ │ Connection 2 │ │ Connection N │               │    │
│  │  │ (strand)     │ │ (strand)     │ │ (strand)     │               │    │
│  │  └──────────────┘ └──────────────┘ └──────────────┘               │    │
│  └─────────────────────────────────────────────────────────────────────┘    │
│                                    │                                        │
│                                    ▼                                        │
│  ┌─────────────────────────────────────────────────────────────────────┐    │
│  │                     SHARED STATE (mutex protected)                  │    │
│  │  - session_states (std::mutex)                                      │    │
│  │  - session_binary_ready (std::mutex)                                │    │
│  │  - connections_ (std::shared_mutex)                                 │    │
│  └─────────────────────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────────────────────┘
                                     │
                                     │ dlopen/dlsym
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│                      APPLICATION .so (my_app.so)                            │
├─────────────────────────────────────────────────────────────────────────────┤
│  GLOBAL STATE (mutex protected)                                             │
│  - g_rooms (std::shared_mutex)                                             │
│  - g_sessions (std::shared_mutex)                                          │
│                                                                             │
│  C API (extern "C")                                                         │
│  - app_get_name()                                                           │
│  - app_create_state() / app_destroy_state()                                │
│  - app_init_ui()                                                            │
│  - app_handle_action()                                                      │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## 3. Kluczowe Komponenty

### 3.1 IO Thread Pool

```cpp
// main.cpp
std::vector<std::thread> threads;
asio::io_context io_context;

// Konfiguracja: domyślnie std::thread::hardware_concurrency()
int thread_count = opts.threads > 0 ? opts.threads : std::thread::hardware_concurrency();

// Start N wątków
for (int i = 0; i < thread_count; ++i) {
    threads.emplace_back([&io_context]() {
        io_context.run();
    });
}

// Wait for all threads
for (auto& t : threads) {
    t.join();
}
```

### 3.2 Strand per Connection

```cpp
// ws/connection.hpp
class connection : public std::enable_shared_from_this<connection> {
private:
    asio::io_context::strand strand_;  // NOWE: strand dla tej połączenia
    // ...
};

// Użycie w async operations:
socket_.async_read_some(asio::buffer(read_buffer_),
    asio::bind_executor(strand_,  // <-- strand zapewnia serializację
        [this, self](std::error_code ec, size_t bytes) {
            // Ten handler jest zawsze wykonywany serialnie
        }));
```

### 3.3 Thread-Safe Session State

```cpp
// main.cpp
#include <shared_mutex>

// Thread-safe session state
static std::unordered_map<std::string, app_state_t> session_states;
static std::shared_mutex session_states_mutex;

// Helper functions
app_state_t get_session_state(const std::string& session_id) {
    std::shared_lock lock(session_states_mutex);
    auto it = session_states.find(session_id);
    return it != session_states.end() ? it->second : nullptr;
}

void set_session_state(const std::string& session_id, app_state_t state) {
    std::unique_lock lock(session_states_mutex);
    session_states[session_id] = state;
}

void erase_session_state(const std::string& session_id) {
    std::unique_lock lock(session_states_mutex);
    session_states.erase(session_id);
}
```

### 3.4 Thread-Safe Connections Map

```cpp
// ws/server.hpp
#include <shared_mutex>

class server {
private:
    mutable std::shared_mutex connections_mutex_;
    std::unordered_map<std::string, connection_ptr> connections_;
    
public:
    void broadcast(const std::string& message) {
        std::shared_lock lock(connections_mutex_);  // read lock
        for (auto& [id, conn] : connections_) {
            conn->send(message);  // send() jest thread-safe (strand)
        }
    }
    
    void add_connection(connection_ptr conn) {
        std::unique_lock lock(connections_mutex_);  // write lock
        connections_[conn->id()] = conn;
    }
    
    void remove_connection(const std::string& id) {
        std::unique_lock lock(connections_mutex_);  // write lock
        connections_.erase(id);
    }
};
```

---

## 4. Thread-Safety dla Aplikacji .so

### 4.1 Nowe API w app_api.h

```cpp
// app_api.h - API version 1.2

// Thread-safety helpers dla aplikacji .so
#ifdef __cplusplus
#include <shared_mutex>
#include <mutex>

namespace streaming::app {
    
// RAII lock guard dla global state
class global_state_lock {
public:
    global_state_lock() { get_mutex().lock(); }
    ~global_state_lock() { get_mutex().unlock(); }
    
    static std::mutex& get_mutex() {
        static std::mutex mutex;
        return mutex;
    }
};

// Shared lock dla read operations
class global_state_shared_lock {
public:
    global_state_shared_lock() { get_mutex().lock_shared(); }
    ~global_state_shared_lock() { get_mutex().unlock_shared(); }
    
    static std::shared_mutex& get_mutex() {
        static std::shared_mutex mutex;
        return mutex;
    }
};

} // namespace streaming::app
#endif
```

### 4.2 Aktualizacja chat_app.cpp

```cpp
// chat_app.cpp

#include <shared_mutex>

// Thread-safe global state
static std::map<std::string, Room> g_rooms;
static std::map<std::string, SessionInfo> g_sessions;
static std::shared_mutex g_rooms_mutex;
static std::shared_mutex g_sessions_mutex;

// Przykład: broadcast_to_room z lock
static void broadcast_to_room(const std::string& room_id, const Message& msg,
                             const std::string& exclude_session = "") {
    std::shared_lock lock(g_rooms_mutex);  // read lock
    auto it = g_rooms.find(room_id);
    if (it == g_rooms.end()) return;
    
    for (const auto& user : it->second.users) {
        if (user.session_id == exclude_session) continue;
        send_message_to_ctx(user.ctx, msg, "messages-list", false);
    }
}

// Przykład: add_user_to_room z lock
static void add_user_to_room(const std::string& room_id, const std::string& nick,
                            const std::string& session_id, app_context_t* ctx) {
    std::unique_lock lock(g_rooms_mutex);  // write lock
    auto it = g_rooms.find(room_id);
    if (it == g_rooms.end()) return;
    
    it->second.users.push_back({nick, session_id, ctx});
}
```

---

## 5. CLI

```bash
# Domyślnie: auto (hardware_concurrency)
./streaming_server

# Ręczne ustawienie liczby wątków
./streaming_server --threads 4

# Wszystkie opcje
./streaming_server --app ./apps/chat.so --port 8089 --threads 8
```

---

## 6. Zmiany w Plikach

| Plik | Zmiany |
|------|--------|
| `src/main.cpp` | IO thread pool, thread-safe session state |
| `src/ws/connection.hpp` | Dodanie `asio::io_context::strand` |
| `src/ws/connection.cpp` | Użycie strand w async operations |
| `src/ws/server.hpp` | `std::shared_mutex` dla connections_ |
| `src/ws/server.cpp` | Thread-safe broadcast, add/remove connection |
| `src/app/app_api.h` | API version 1.2, thread-safety helpers |
| `src/app/cli.hpp` | Dodanie opcji `--threads` |
| `src/app/cli.cpp` | Parsing `--threads` |
| `src/apps/chat_app.cpp` | Mutex dla g_rooms, g_sessions |

---

## 7. Ryzyka i Kompromisy

### Ryzyka
1. **Deadlock** - możliwy przy nieprawidłowej kolejności lockowania
   - *Rozwiązanie*: Zawsze lockuj w kolejności: connections → sessions → rooms
   
2. **Performance overhead** - mutex contention przy wielu wątkach
   - *Rozwiązanie*: Używaj `shared_mutex` dla read-heavy operations

3. **Broadcast latency** - wysyłanie do wielu klientów
   - *Rozwiązanie*: Strand per connection zapewnia non-blocking send

### Kompromisy
- **Prostota vs Wydajność**: Strand jest prostszy niż lock-free queue
- **Kompatybilność**: Aplikacje .so muszą być aktualizowane dla thread-safety

---

## 8. Testowanie

### Thread Sanitizer
```bash
make CXXFLAGS="-g -O1 -fsanitize=thread"
./streaming_server --threads 4
```

### Benchmark
```bash
python benchmark/benchmark.py --clients 100 --requests 1000
```

---

## 9. Oczekiwane Wyniki

| Metryka | Single-threaded | Multi-threaded (4 threads) |
|---------|-----------------|---------------------------|
| Req/s | ~21,000 | ~60,000+ |
| Latencja | 0.06ms | < 0.05ms |
| CPU utilization | 25% (1 core) | 100% (4 cores) |

---

*Implementacja w: `src/main.cpp`, `src/ws/connection.cpp`, `src/ws/server.cpp`, `src/app/app_api.h`*