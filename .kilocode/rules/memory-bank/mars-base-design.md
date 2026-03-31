# Mars Base Simulator - Dokument Projektowy

## Wersja: 1.0
## Data: 2026-03-30
## Status: 📝 Projekt

---

## 1. Overview

### Cel
Stworzyć **zaawansowaną grę idle/simulation** typu "Mars Base Simulator" która:
1. Testuje API serwera i protokół komunikacji pod obciążeniem
2. Ma elementy globalnego stanu (synchronizacja między graczami)
3. Jest złożona - więcej niż prosty counter/chat

### Kluczowe Cechy
- **Idle Game** - automatyczna produkcja zasobów (tick-based)
- **MMO-lite** - jedna wspólna baza dla wszystkich graczy
- **Server-driven UI** - wszystkie aktualizacje przez WebSocket
- **Thread-safe** - obsługa wielu graczy równolegle

---

## 2. Mechaniki Gry

### 2.1 Struktury

| Struktura | Koszt | Produkcja | Opis |
|-----------|-------|-----------|------|
| **Habitat** | 100 Minerals | +1 Population Cap | Podstawowy moduł mieszkalny |
| **Solar Panel** | 50 Minerals | +10 Energy/h | Źródło energii |
| **Water Extractor** | 80 Minerals, 5 Energy | +5 Water/h | Wydobycie wody |
| **Oxygen Generator** | 100 Minerals, 10 Energy | +8 Oxygen/h | Produkcja tlenu |
| **Mining Rig** | 150 Minerals, 15 Energy | +20 Minerals/h | Wydobycie minerałów |
| **Greenhouse** | 200 Minerals, 5 Water | +10 Food/h | Produkcja jedzenia |
| **Storage** | 75 Minerals | +100 Storage Cap | Magazyn zasobów |

### 2.2 Zasoby

| Zasób | Opis | Przechowywanie |
|-------|------|----------------|
| **Energy** | Paliwo dla struktur | Globalne (nieograniczone) |
| **Water** | Wymagane dla Greenhouse | Globalne (Storage) |
| **Oxygen** | Wymagane dla Habitat | Globalne (Storage) |
| **Minerals** | Waluta budowlana | Globalne (Storage) |
| **Food** | Wymagane dla populacji | Globalne (Storage) |
| **Population** | Liczba kolonistów | Globalne (Habitat Cap) |

### 2.3 Produkcja (Tick System)

```
TICK_INTERVAL = 1 sekunda

Każdy tick:
1. Oblicz produkcję: production_rate / 3600 (per tick)
2. Dodaj zasoby do globalnego magazynu
3. Sprawdź limity (Storage Cap)
4. Zużyj zasoby (Energy dla struktur, Water dla Greenhouse)
5. Broadcast aktualizacji do wszystkich graczy
```

### 2.4 Upgrade System

| Level | Mnożnik produkcji | Koszt ulepszenia |
|-------|-------------------|------------------|
| 1 | 1.0x | - |
| 2 | 1.5x | 200 Minerals |
| 3 | 2.0x | 500 Minerals |
| 4 | 3.0x | 1000 Minerals |
| 5 | 5.0x | 2500 Minerals |

### 2.5 Global Events

| Event | Efekt | Czas trwania | Wymagana reakcja |
|-------|-------|--------------|------------------|
| **Meteor Storm** | -50% Energy production | 30s | Zbudować bunkier |
| **Solar Flare** | +100% Energy, -20% Oxygen | 20s | Automatyczny |
| **Dust Storm** | -30% Solar Panel efficiency | 45s | Wyczyścić panele |
| **Supply Drop** | +500 Minerals | Jednorazowy | Kliknąć "Collect" |

---

## 3. Globalny Stan (Synchronizacja)

### 3.1 Architektura Stanu

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                         GLOBAL STATE (g_base)                               │
├─────────────────────────────────────────────────────────────────────────────┤
│  Resources (g_resources)                                                    │
│  - energy: double                                                           │
│  - water: double                                                            │
│  - oxygen: double                                                           │
│  - minerals: double                                                         │
│  - food: double                                                             │
│  - storage_capacity: uint32                                                 │
│                                                                             │
│  Structures (g_structures) - map<StructureType, StructureInfo>              │
│  - count: uint16                                                            │
│  - level: uint8                                                             │
│  - total_production: double                                                 │
│                                                                             │
│  Population (g_population)                                                  │
│  - current: uint32                                                          │
│  - capacity: uint32                                                         │
│                                                                             │
│  Events (g_active_events) - vector<ActiveEvent>                             │
│  - event_type: EventType                                                    │
│  - end_time: uint64                                                         │
│  - progress: double                                                         │
└─────────────────────────────────────────────────────────────────────────────┘
                                     │
                                     │ std::shared_mutex (g_base_mutex)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│                      PLAYER CONTRIBUTIONS (g_contributions)                 │
├─────────────────────────────────────────────────────────────────────────────┤
│  map<session_id, PlayerStats>                                               │
│  - nick: string                                                             │
│  - structures_built: uint32                                                 │
│  - resources_contributed: map<ResourceType, double>                         │
│  - events_resolved: uint32                                                  │
│  - joined_at: uint64                                                        │
└─────────────────────────────────────────────────────────────────────────────┘
                                     │
                                     │ std::shared_mutex (g_contributions_mutex)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│                      PLAYER SESSIONS (g_sessions)                           │
├─────────────────────────────────────────────────────────────────────────────┤
│  map<session_id, SessionInfo>                                               │
│  - state: mars_state*                                                       │
│  - ctx: app_context_t*                                                      │
│  - last_tick: uint64                                                        │
└─────────────────────────────────────────────────────────────────────────────┘
```

### 3.2 Thread-Safety

```cpp
// Kolejność lockowania (aby uniknąć deadlock):
// 1. g_base_mutex (resources, structures, population)
// 2. g_contributions_mutex (player stats)
// 3. g_sessions_mutex (player sessions)

static std::shared_mutex g_base_mutex;
static std::shared_mutex g_contributions_mutex;
static std::shared_mutex g_sessions_mutex;

// Przykład: budowa struktury
void build_structure(app_context_t* ctx, StructureType type) {
    // 1. Sprawdź zasoby (read lock)
    {
        std::shared_lock lock(g_base_mutex);
        if (g_resources.minerals < STRUCTURE_COSTS[type]) {
            send_error(ctx, "Not enough minerals!");
            return;
        }
    }
    
    // 2. Aktualizuj zasoby i struktury (write lock)
    {
        std::unique_lock lock(g_base_mutex);
        g_resources.minerals -= STRUCTURE_COSTS[type];
        g_structures[type].count++;
        recalculate_production();
    }
    
    // 3. Aktualizuj wkład gracza (write lock)
    {
        std::unique_lock lock(g_contributions_mutex);
        g_contributions[ctx->session_id].structures_built++;
    }
    
    // 4. Broadcast do wszystkich graczy
    broadcast_base_update();
}
```

### 3.3 Tick System

```cpp
// Tick co 1 sekundę - uruchamiany przez asio::steady_timer
void tick_handler(asio::io_context& io) {
    static asio::steady_timer timer(io);
    
    timer.expires_after(std::chrono::seconds(1));
    timer.async_wait([&io](std::error_code ec) {
        if (!ec) {
            process_tick();
            tick_handler(io);  // Re-schedule
        }
    });
}

void process_tick() {
    std::unique_lock lock(g_base_mutex);
    
    // 1. Produkcja zasobów
    g_resources.energy += g_structures[STRUCTURE_SOLAR_PANEL].total_production / 3600.0;
    g_resources.water += g_structures[STRUCTURE_WATER_EXTRACTOR].total_production / 3600.0;
    // ... itd.
    
    // 2. Zużycie zasobów
    g_resources.energy -= calculate_energy_consumption() / 3600.0;
    g_resources.water -= g_structures[STRUCTURE_GREENHOUSE].count * 0.001; // Water per greenhouse
    
    // 3. Sprawdź limity
    if (g_resources.minerals > g_resources.storage_capacity) {
        g_resources.minerals = g_resources.storage_capacity;
    }
    
    // 4. Przetwórz eventy
    process_active_events();
    
    lock.unlock();
    
    // 5. Broadcast aktualizacji
    broadcast_tick_update();
}
```

---

## 4. UI Components

### 4.1 Główny Layout

```
┌─────────────────────────────────────────────────────────────────────────────┐
│  HEADER: "Mars Base Simulator"                    Players: 5 | Time: 12:34 │
├─────────────────────────────────────────────────────────────────────────────┤
│                                                                             │
│  ┌─────────────────────────────────┐  ┌─────────────────────────────────┐  │
│  │       RESOURCE DASHBOARD        │  │         BUILD PANEL             │  │
│  │  ⚡ Energy:  1234.5 (+50/h)    │  │  [Habitat]      100 Minerals    │  │
│  │  💧 Water:    567.8 (+5/h)     │  │  [Solar Panel]   50 Minerals    │  │
│  │  🌬️ Oxygen:   890.2 (+8/h)     │  │  [Water Ext.]    80 Minerals    │  │
│  │  ite Minerals: 2345.0 (+20/h)  │  │  [Oxygen Gen.]  100 Minerals    │  │
│  │  🍎 Food:     345.6 (+10/h)    │  │  [Mining Rig]   150 Minerals    │  │
│  │  👥 Population: 12/20          │  │  [Greenhouse]   200 Minerals    │  │
│  └─────────────────────────────────┘  └─────────────────────────────────┘  │
│                                                                             │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │                      BASE GRID (10x6)                               │   │
│  │  [H] [H] [S] [S] [S] [W] [W] [O] [O] [M]                          │   │
│  │  [H] [H] [S] [S] [S] [W] [W] [O] [O] [M]                          │   │
│  │  [G] [G] [G] [.] [.] [.] [.] [.] [.] [.]                          │   │
│  │  [.] [.] [.] [.] [.] [.] [.] [.] [.] [.]                          │   │
│  │  [.] [.] [.] [.] [.] [.] [.] [.] [.] [.]                          │   │
│  │  [.] [.] [.] [.] [.] [.] [.] [.] [.] [.]                          │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                                                             │
│  ┌──────────────────────────────┐  ┌───────────────────────────────────┐   │
│  │       EVENT LOG              │  │       PLAYER LIST                 │   │
│  │  [12:34] Player1 built Solar │  │  🟢 Player1 - 5 structures       │   │
│  │  [12:33] Meteor Storm ended  │  │  🟢 Player2 - 3 structures       │   │
│  │  [12:32] Player2 upgraded    │  │  🟢 Player3 - 2 structures       │   │
│  └──────────────────────────────┘  └───────────────────────────────────┘   │
│                                                                             │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │  ACTIVE EVENT: 🌟 Solar Flare (+100% Energy) - 15s remaining       │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────────┘
```

### 4.2 Komponenty UI (ui::element)

#### Resource Dashboard
```cpp
void init_resource_dashboard(app_context_t* ctx) {
    // Container
    app::send_element(ctx, ui::elements::div("resource-dashboard")
        .parent("main-container")
        .style("display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; padding: 10px; background: #1a1a2e; border-radius: 8px;"));
    
    // Energy
    app::send_element(ctx, ui::elements::div("resource-energy")
        .parent("resource-dashboard")
        .style("padding: 10px; background: #16213e; border-radius: 4px;"));
    app::send_element(ctx, ui::elements::span("energy-label")
        .parent("resource-energy")
        .text("⚡ Energy")
        .style("color: #ffd700; font-weight: bold;"));
    app::send_element(ctx, ui::elements::span("energy-value")
        .parent("resource-energy")
        .attr("data-id", "1")  // DATA_UPDATE binding
        .text("0.0")
        .style("color: white; font-size: 18px; margin-left: 10px;"));
    app::send_element(ctx, ui::elements::span("energy-rate")
        .parent("resource-energy")
        .attr("data-id", "2")
        .text("(+0/h)")
        .style("color: #4ade80; font-size: 12px; margin-left: 5px;"));
    
    // ... podobnie dla innych zasobów
}
```

#### Build Panel
```cpp
void init_build_panel(app_context_t* ctx) {
    app::send_element(ctx, ui::elements::div("build-panel")
        .parent("main-container")
        .style("padding: 10px; background: #1a1a2e; border-radius: 8px;"));
    
    app::send_element(ctx, ui::elements::h3("build-title")
        .parent("build-panel")
        .text("Build Structures")
        .style("color: white; margin: 0 0 10px 0;"));
    
    // Build buttons
    for (int i = 0; i < STRUCTURE_COUNT; i++) {
        std::string btn_id = "build-btn-" + std::to_string(i);
        app::send_element(ctx, ui::elements::button(btn_id)
            .parent("build-panel")
            .text(structure_names[i] + " - " + std::to_string(structure_costs[i]) + " Minerals")
            .style("display: block; width: 100%; padding: 8px; margin: 5px 0; background: #0f3460; color: white; border: none; border-radius: 4px; cursor: pointer;")
            .on("click"));
    }
}
```

#### Base Grid
```cpp
void init_base_grid(app_context_t* ctx) {
    app::send_element(ctx, ui::elements::div("base-grid")
        .parent("main-container")
        .style("display: grid; grid-template-columns: repeat(10, 40px); gap: 4px; padding: 10px; background: #1a1a2e; border-radius: 8px; justify-content: center;"));
    
    for (int y = 0; y < 6; y++) {
        for (int x = 0; x < 10; x++) {
            std::string cell_id = "cell-" + std::to_string(y) + "-" + std::to_string(x);
            app::send_element(ctx, ui::elements::div(cell_id)
                .parent("base-grid")
                .style("width: 40px; height: 40px; background: #16213e; border-radius: 4px; display: flex; align-items: center; justify-content: center; font-size: 20px;")
                .on("click"));  // Kliknięcie otwiera menu budowy
        }
    }
}
```

#### Event Log
```cpp
void init_event_log(app_context_t* ctx) {
    app::send_element(ctx, ui::elements::div("event-log")
        .parent("main-container")
        .style("height: 150px; overflow-y: auto; padding: 10px; background: #1a1a2e; border-radius: 8px;"));
    
    app::send_element(ctx, ui::elements::div("event-log-content")
        .parent("event-log")
        .style("display: flex; flex-direction: column; gap: 4px;"));
}

void add_event_log_entry(app_context_t* ctx, const std::string& message) {
    uint64_t timestamp = current_timestamp();
    std::string time_str = format_time(timestamp);
    std::string entry_id = "event-" + std::to_string(timestamp);
    
    app::send_element(ctx, ui::elements::div(entry_id)
        .parent("event-log-content")
        .text("[" + time_str + "] " + message)
        .style("color: #a0a0a0; font-size: 12px; padding: 4px; background: #16213e; border-radius: 2px;"));
}
```

#### Active Event Banner
```cpp
void show_active_event(app_context_t* ctx, const ActiveEvent& event) {
    app::send_element(ctx, ui::elements::div("active-event-banner")
        .parent("main-container")
        .style("padding: 10px; background: linear-gradient(90deg, #ff6b6b, #ffa500); border-radius: 8px; color: white; font-weight: bold; text-align: center;"));
    
    app::send_element(ctx, ui::elements::span("event-text")
        .parent("active-event-banner")
        .text(get_event_name(event.type) + " - " + std::to_string(event.remaining_seconds) + "s remaining"));
}
```

---

## 5. Analiza API/Protokołu

### 5.1 Co Jest Możliwe z Obecnym API

| Funkcjonalność | API | Status |
|----------------|-----|--------|
| Global state z thread-safety | `std::shared_mutex`, `global_state_lock` | ✅ Dostępne |
| Per-session state | `app_create_state()`, `app_destroy_state()` | ✅ Dostępne |
| Broadcast do wszystkich | `ws::server::broadcast()` | ✅ Dostępne |
| Szybkie aktualizacje liczb | `DATA_UPDATE` (data-id) | ✅ Dostępne |
| Aktualizacje tekstu | `UPDATE_COMPONENT` | ✅ Dostępne |
| Dynamiczne komponenty | `LOAD_COMPONENT`, `REMOVE_COMPONENT` | ✅ Dostępne |
| User actions | `USER_ACTION` (click, input, keydown) | ✅ Dostępne |

### 5.2 Co Wymaga Rozszerzenia

| Funkcjonalność | Problem | Rozwiązanie |
|----------------|---------|-------------|
| **Tick System** | Brak periodic timer w API | Dodać `asio::steady_timer` w `app_init_ui()` |
| **Batch Updates** | Każda aktualizacja osobno | Dodać `BATCH` flag w protokole (opcjonalne) |
| **Server-Push Events** | Brak mechanizmu push | Zaimplementować w `tick_handler()` |
| **Resource Rates** | Brak typu float w DATA_UPDATE | Użyć `send_data_update_float64()` |

### 5.3 Implementacja Tick System

```cpp
// W app_init_ui() - start tick timer
static std::atomic<bool> g_tick_running{false};
static asio::steady_timer* g_tick_timer = nullptr;

void start_tick_timer(asio::io_context& io) {
    if (g_tick_running.exchange(true)) return;  // Already running
    
    g_tick_timer = new asio::steady_timer(io);
    schedule_tick();
}

void schedule_tick() {
    g_tick_timer->expires_after(std::chrono::seconds(1));
    g_tick_timer->async_wait([](std::error_code ec) {
        if (!ec) {
            process_tick();
            schedule_tick();
        }
    });
}
```

**Problem**: Jak dostać `asio::io_context` w aplikacji .so?

**Rozwiązanie**: Dodać `io_context` do `app_context_t` w API 1.3:

```cpp
// app_api.h - API version 1.3
struct app_context {
    void* connection;
    const char* session_id;
    void* io_context;  // NOWE: asio::io_context*
    void* reserved[3];
};
```

### 5.4 Alternatywne Rozwiązanie (bez zmian API)

Użyć `std::thread` z `std::this_thread::sleep_for`:

```cpp
static std::thread g_tick_thread;
static std::atomic<bool> g_tick_running{false};

void start_tick_thread() {
    if (g_tick_running.exchange(true)) return;
    
    g_tick_thread = std::thread([]() {
        while (g_tick_running) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            process_tick();
            broadcast_tick_update();
        }
    });
}

// W app_destroy_state() - zatrzymaj thread
void stop_tick_thread() {
    g_tick_running = false;
    if (g_tick_thread.joinable()) {
        g_tick_thread.join();
    }
}
```

---

## 6. Struktura Danych

### 6.1 Global State

```cpp
// Typy wyliczeniowe
enum StructureType : uint8_t {
    STRUCTURE_HABITAT = 0,
    STRUCTURE_SOLAR_PANEL = 1,
    STRUCTURE_WATER_EXTRACTOR = 2,
    STRUCTURE_OXYGEN_GENERATOR = 3,
    STRUCTURE_MINING_RIG = 4,
    STRUCTURE_GREENHOUSE = 5,
    STRUCTURE_STORAGE = 6,
    STRUCTURE_COUNT = 7
};

enum EventType : uint8_t {
    EVENT_METEOR_STORM = 0,
    EVENT_SOLAR_FLARE = 1,
    EVENT_DUST_STORM = 2,
    EVENT_SUPPLY_DROP = 3
};

// Struktury danych
struct Resources {
    double energy = 100.0;
    double water = 50.0;
    double oxygen = 80.0;
    double minerals = 200.0;
    double food = 30.0;
    uint32_t storage_capacity = 1000;
};

struct StructureInfo {
    uint16_t count = 0;
    uint8_t level = 1;
    double base_production = 0.0;
    double total_production = 0.0;
};

struct ActiveEvent {
    EventType type;
    uint64_t start_time;
    uint64_t end_time;
    uint8_t progress = 0;
};

struct BaseState {
    Resources resources;
    std::array<StructureInfo, STRUCTURE_COUNT> structures;
    uint32_t population = 0;
    uint32_t population_capacity = 0;
    std::vector<ActiveEvent> active_events;
    std::array<std::array<StructureType, 10>, 6> grid;  // 10x6 grid
};

// Global state
static BaseState g_base;
static std::shared_mutex g_base_mutex;
```

### 6.2 Per-Session State

```cpp
struct PlayerStats {
    std::string nick;
    uint32_t structures_built = 0;
    double minerals_contributed = 0.0;
    uint32_t events_resolved = 0;
    uint64_t joined_at = 0;
};

struct mars_state {
    std::string session_id;
    std::string nick;
    PlayerStats stats;
    bool initialized = false;
};

// Player contributions
static std::map<std::string, PlayerStats> g_contributions;
static std::shared_mutex g_contributions_mutex;

// Session registry
static std::map<std::string, mars_state*> g_sessions;
static std::shared_mutex g_sessions_mutex;
```

### 6.3 Stałe Gry

```cpp
// Koszty struktur
constexpr uint32_t STRUCTURE_COSTS[] = {
    100,  // Habitat
    50,   // Solar Panel
    80,   // Water Extractor
    100,  // Oxygen Generator
    150,  // Mining Rig
    200,  // Greenhouse
    75    // Storage
};

// Bazowa produkcja (per hour)
constexpr double BASE_PRODUCTION[] = {
    0,     // Habitat (nie produkuje)
    10.0,  // Solar Panel -> Energy
    5.0,   // Water Extractor -> Water
    8.0,   // Oxygen Generator -> Oxygen
    20.0,  // Mining Rig -> Minerals
    10.0,  // Greenhouse -> Food
    0      // Storage (nie produkuje)
};

// Zużycie energii (per hour)
constexpr double ENERGY_CONSUMPTION[] = {
    0,    // Habitat
    0,    // Solar Panel (produkuje)
    5.0,  // Water Extractor
    10.0, // Oxygen Generator
    15.0, // Mining Rig
    5.0,  // Greenhouse
    0     // Storage
};

// Mnożniki ulepszeń
constexpr double LEVEL_MULTIPLIERS[] = {
    1.0,   // Level 1
    1.5,   // Level 2
    2.0,   // Level 3
    3.0,   // Level 4
    5.0    // Level 5
};
```

---

## 7. Przepływ Danych

### 7.1 Inicjalizacja

```
1. Browser: GET / → HTTP Server → bootstrap HTML
2. Browser: WS connect → Server: HELLO
3. Server: LOAD_JS_MODULE (binary client)
4. Client: eval(code), switch to binary mode
5. App: app_create_state() → new mars_state()
6. App: app_init_ui() → init_all_components()
7. Server: LOAD_COMPONENT (resource dashboard)
8. Server: LOAD_COMPONENT (build panel)
9. Server: LOAD_COMPONENT (base grid)
10. Server: LOAD_COMPONENT (event log)
11. Server: LOAD_COMPONENT (player list)
12. App: start_tick_thread()
```

### 7.2 Tick Update (co 1 sekundę)

```
1. tick_thread: process_tick()
   - Oblicz produkcję
   - Aktualizuj zasoby
   - Przetwórz eventy
2. tick_thread: broadcast_tick_update()
   - Dla każdego gracza:
     - DATA_UPDATE (energy, water, oxygen, minerals, food)
     - UPDATE_COMPONENT (production rates)
     - UPDATE_COMPONENT (active event progress)
```

### 7.3 Budowa Struktury

```
1. Browser: USER_ACTION (click "build-btn-1")
2. App: app_handle_action()
   - Sprawdź zasoby (read lock)
   - Aktualizuj zasoby (write lock)
   - Aktualizuj strukturę (write lock)
   - Aktualizuj wkład gracza (write lock)
3. App: broadcast_base_update()
   - Dla każdego gracza:
     - UPDATE_COMPONENT (minerals)
     - UPDATE_COMPONENT (structure count)
     - LOAD_COMPONENT (new grid cell)
     - LOAD_COMPONENT (event log entry)
```

### 7.4 Global Event

```
1. tick_thread: check_event_trigger()
   - Losowo (5% szans na tick)
   - Utwórz ActiveEvent
2. tick_thread: broadcast_event_start()
   - Dla każdego gracza:
     - LOAD_COMPONENT (event banner)
     - UPDATE_COMPONENT (production rates)
3. tick_thread: process_event_tick()
   - Aktualizuj progress
   - Sprawdź koniec
4. tick_thread: broadcast_event_end()
   - REMOVE_COMPONENT (event banner)
   - UPDATE_COMPONENT (production rates)
   - LOAD_COMPONENT (event log entry)
```

---

## 8. Problemy do Rozwiązania

### 8.1 Tick System bez io_context

**Problem**: Aplikacja .so nie ma dostępu do `asio::io_context`.

**Rozwiązania**:
1. **Opcja A**: Dodać `io_context` do `app_context_t` (API 1.3)
2. **Opcja B**: Użyć `std::thread` z `sleep_for` (prostsze, działa teraz)
3. **Opcja C**: Zaimplementować tick w `app_handle_action()` na podstawie timestamp

**Rekomendacja**: Opcja B dla MVP, Opcja A dla produkcyjnej wersji.

### 8.2 Broadcast Efficiency

**Problem**: Przy 100+ graczach, broadcast może być wolny.

**Rozwiązania**:
1. Użyć `DATA_UPDATE` zamiast `UPDATE_COMPONENT` gdzie możliwe
2. Batch updates (wymaga rozszerzenia protokołu)
3. Throttle updates (co 2-3 ticki zamiast każdego)

### 8.3 Grid State Synchronization

**Problem**: Jak synchronizować stan gridu między graczami?

**Rozwiązanie**: 
- Grid jest częścią `g_base`
- Każda zmiana (budowa) aktualizuje grid
- Nowi gracze otrzymują pełny stan gridu w `app_init_ui()`

---

## 9. Plan Implementacji

### Faza 1: MVP (Podstawy)
1. ✅ Stworzyć plik `src/apps/mars_base_app.cpp`
2. ✅ Zaimplementować strukturę danych (g_base, g_sessions)
3. ✅ Zaimplementować UI (dashboard, build panel, grid)
4. ✅ Zaimplementować budowę struktur
5. ✅ Zaimplementować tick system (std::thread)

### Faza 2: Produkcja
1. ✅ Zaimplementować produkcję zasobów
2. ✅ Zaimplementować zużycie zasobów
3. ✅ Zaimplementować limity (Storage Cap)
4. ✅ Zaimplementować Population

### Faza 3: MMO Features
1. ✅ Zaimplementować Player Contributions
2. ✅ Zaimplementować Player List
3. ✅ Zaimplementować Event Log
4. ✅ Zaimplementować Ranking

### Faza 4: Events
1. ✅ Zaimplementować Global Events
2. ✅ Zaimplementować Event Banner
3. ✅ Zaimplementować Event Effects

### Faza 5: Upgrades
1. ✅ Zaimplementować Upgrade System
2. ✅ Zaimplementować Level Multipliers

---

## 10. Testowanie

### 10.1 Thread Safety
```bash
make CXXFLAGS="-g -O1 -fsanitize=thread"
./streaming_server --app ./apps/mars_base.so --threads 4
```

### 10.2 Load Testing
```bash
python benchmark/benchmark.py --clients 50 --requests 100
```

### 10.3 Manual Testing
1. Otwórz 2+ okna przeglądarki
2. Sprawdź synchronizację zasobów
3. Zbuduj strukturę w jednym oknie
4. Sprawdź aktualizację w drugim oknie

---

## 11. Podsumowanie

### Główne Mechaniki Gry
- **Idle Production** - automatyczna produkcja zasobów co sekundę
- **Building** - 7 typów struktur z różnymi funkcjami
- **Upgrades** - 5 poziomów ulepszeń dla każdej struktury
- **Global Events** - 4 typy eventów wpływających na produkcję

### Struktura Globalnego Stanu
- `g_base` - zasoby, struktury, populacja, eventy
- `g_contributions` - wkład graczy
- `g_sessions` - sesje graczy
- Thread-safety przez `std::shared_mutex`

### UI Components
- Resource Dashboard (6 zasobów z data-id)
- Build Panel (7 przycisków)
- Base Grid (10x6 cells)
- Event Log (scrollable)
- Player List (online players)
- Active Event Banner

### Luki w API/Protokole
1. **Tick System** - wymaga `std::thread` lub rozszerzenia API
2. **Batch Updates** - opcjonalne dla wydajności
3. **io_context access** - przydatne dla timerów ASIO

### Rekomendacja
Zaimplementować MVP z `std::thread` dla tick system, następnie rozważyć rozszerzenie API do wersji 1.3 z `io_context` w `app_context_t`.

---

*Dokument stworzony dla: Streaming Frontend Framework*
*Target: `src/apps/mars_base_app.cpp` → `apps/mars_base.so`*