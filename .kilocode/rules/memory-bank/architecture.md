# Architecture: Streaming Frontend Framework

## Overview Systemu

System składa się z trzech głównych warstw:
1. **Backend (C++)** - Serwer HTTP + WebSocket + Component Registry
2. **Transport** - Protokół komunikacji oparty na JSON przez WebSocket
3. **Frontend (Vanilla JS)** - Minimalny bootstrap obsługujący komunikaty WS

---

## Diagram Architektury

```
┌─────────────────────────────────────────────────────────────────┐
│                         BROWSER (Client)                        │
│  ┌────────────────────────────────────────────────────────────┐ │
│  │                    Bootstrap HTML (~2KB)                   │ │
│  │  ┌─────────────┐  ┌─────────────┐  ┌──────────────────┐   │ │
│  │  │ WS Client   │  │ Component   │  │ Event Handlers   │   │ │
│  │  │ (łączność)  │  │ Renderer    │  │ (klik, input)    │   │ │
│  │  └──────┬──────┘  └──────┬──────┘  └────────┬─────────┘   │ │
│  │         │                │                   │             │ │
│  │         └────────────────┼───────────────────┘             │ │
│  │                          │                                 │ │
│  │                    ┌─────┴─────┐                          │ │
│  │                    │    DOM    │                          │ │
│  │                    └───────────┘                          │ │
│  └────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────┘
                              │
                              │ WebSocket (JSON)
                              │
┌─────────────────────────────┼───────────────────────────────────┐
│                      SERVER (C++)                               │
│  ┌────────────────────────────────────────────────────────────┐ │
│  │                    Main Event Loop                         │ │
│  │  ┌─────────────┐  ┌─────────────┐  ┌──────────────────┐   │ │
│  │  │ HTTP Server │  │ WS Server   │  │ Component        │   │ │
│  │  │ (bootstrap) │  │ (komunikacja)│  │ Registry         │   │ │
│  │  └──────┬──────┘  └──────┬──────┘  └────────┬─────────┘   │ │
│  │         │                │                   │             │ │
│  │         └────────────────┼───────────────────┘             │ │
│  │                          │                                 │ │
│  │                    ┌─────┴─────┐                          │ │
│  │                    │  Router   │                          │ │
│  │                    │  (akcje)  │                          │ │
│  │                    └───────────┘                          │ │
│  └────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────┘
```

---

## Komponenty Backendu

### 1. HTTP Server (`src/http/`)

**Odpowiedzialność:**
- Obsługa żądań GET na endpoint `/` 
- Serwowanie minimalnego bootstrap HTML
- Obsługa żądań GET na endpoint `/ws` (upgrade do WebSocket)

**Struktura plików:**
```
src/http/
├── http_server.h      # Deklaracje API serwera HTTP
├── http_server.c      # Implementacja serwera
├── request.h          # Struktura żądania HTTP
├── request.c          # Parser żądań
├── response.h         # Struktura odpowiedzi HTTP
└── response.c         # Generator odpowiedzi
```

**Kluczowe funkcje:**
```c
// Inicjalizacja serwera HTTP
int http_server_init(int port);

// Główna pętla obsługująca połączenia
void http_server_listen(void);

// Obsługa żądania HTTP
void http_handle_request(int client_fd, http_request_t* request);

// Generowanie odpowiedzi bootstrap
void http_send_bootstrap(int client_fd);
```

### 2. WebSocket Server (`src/ws/`)

**Odpowiedzialność:**
- Handshake WebSocket (upgrade z HTTP)
- Framing/deframing wiadomości
- Zarządzanie połączeniami klientów
- Broadcast wiadomości do wszystkich klientów

**Struktura plików:**
```
src/ws/
├── ws_server.h        # Deklaracje API serwera WS
├── ws_server.c        # Implementacja serwera
├── frame.h            # Struktura ramki WS
├── frame.c            # Parser/generator ramek
├── client.h           # Struktura klienta
└── client.c           # Zarządzanie klientami
```

**Kluczowe funkcje:**
```c
// Inicjalizacja serwera WS
int ws_server_init(int port);

// Handshake - upgrade z HTTP
int ws_perform_handshake(int client_fd, http_request_t* request);

// Wysyłanie wiadomości do klienta
int ws_send(int client_fd, const char* message, size_t len);

// Wysyłanie do wszystkich klientów
void ws_broadcast(const char* message, size_t len);

// Obsługa przychodzących wiadomości
void ws_on_message(ws_client_t* client, const char* message, size_t len);
```

### 3. Component Registry (`src/components/`)

**Odpowiedzialność:**
- Przechowywanie definicji komponentów
- Serializacja komponentów do JSON
- Zarządzanie stanem aplikacji

**Struktura plików:**
```
src/components/
├── registry.h         # Deklaracje rejestru
├── registry.c         # Implementacja rejestru
├── component.h        # Struktura komponentu
├── component.c        # Operacje na komponentach
├── json_utils.h       # Narzędzia JSON
└── json_utils.c       # Implementacja JSON utils
```

**Struktura komponentu:**
```c
typedef struct {
    char* id;              // Unikalny identyfikator
    char* tag;             // Tag HTML (div, span, button, etc.)
    char* parent_id;       // ID rodzica (lub NULL dla root)
    char** classes;        // Klasy CSS
    size_t class_count;    // Liczba klas
    char* style;           // Inline style
    char* text_content;    // Treść tekstowa
    char* inner_html;      // Wewnętrzny HTML
    attribute_t* attrs;    // Atrybuty HTML
    size_t attr_count;     // Liczba atrybutów
    event_handler_t* events; // Obsługiwane zdarzenia
    size_t event_count;    // Liczba zdarzeń
} component_t;
```

**Kluczowe funkcje:**
```c
// Inicjalizacja rejestru
void registry_init(void);

// Rejestracja komponentu
void registry_register(const char* id, component_t* component);

// Pobranie komponentu
component_t* registry_get(const char* id);

// Serializacja do JSON
char* component_to_json(const component_t* component);

// Usunięcie komponentu
void registry_remove(const char* id);
```

### 4. Router / Handler (`src/router/`)

**Odpowiedzialność:**
- Routing komunikatów przychodzących
- Obsługa akcji użytkownika
- Aktualizacja stanu aplikacji

**Struktura plików:**
```
src/router/
├── router.h           # Deklaracje routera
├── router.c           # Implementacja routera
├── actions.h          # Definicje akcji
└── actions.c          # Implementacja akcji
```

---

## Protokół Komunikacji WebSocket

### Typy Komunikatów

| Typ | Kierunek | Opis |
|-----|----------|------|
| `HELLO` | Server → Client | Powitanie po połączeniu |
| `LOAD_COMPONENT` | Server → Client | Załaduj komponent do DOM |
| `UPDATE_COMPONENT` | Server → Client | Aktualizuj istniejący komponent |
| `REMOVE_COMPONENT` | Server → Client | Usuń komponent z DOM |
| `DATA_UPDATE` | Server → Client | Aktualizacja danych |
| `USER_ACTION` | Client → Server | Akcja użytkownika (klik, input) |
| `EXECUTE_SCRIPT` | Server → Client | Wykonaj kod JS |
| `ERROR` | Bidirectional | Komunikat błędu |

### Format Komunikatów

#### HELLO (Server → Client)
```json
{
    "type": "HELLO",
    "payload": {
        "sessionId": "abc123",
        "version": "1.0.0"
    }
}
```

#### LOAD_COMPONENT (Server → Client)
```json
{
    "type": "LOAD_COMPONENT",
    "payload": {
        "id": "button-1",
        "tag": "button",
        "parentId": "container",
        "classes": ["btn", "btn-primary"],
        "textContent": "Click me",
        "attributes": {
            "type": "button"
        },
        "events": ["click"]
    }
}
```

#### UPDATE_COMPONENT (Server → Client)
```json
{
    "type": "UPDATE_COMPONENT",
    "payload": {
        "id": "button-1",
        "updates": {
            "textContent": "Clicked!",
            "classes": ["btn", "btn-success"]
        }
    }
}
```

#### REMOVE_COMPONENT (Server → Client)
```json
{
    "type": "REMOVE_COMPONENT",
    "payload": {
        "id": "button-1"
    }
}
```

#### USER_ACTION (Client → Server)
```json
{
    "type": "USER_ACTION",
    "payload": {
        "componentId": "button-1",
        "action": "click",
        "data": {}
    }
}
```

#### DATA_UPDATE (Server → Client)
```json
{
    "type": "DATA_UPDATE",
    "payload": {
        "key": "counter",
        "value": 42
    }
}
```

#### EXECUTE_SCRIPT (Server → Client)
```json
{
    "type": "EXECUTE_SCRIPT",
    "payload": {
        "script": "console.log('Hello from server!');"
    }
}
```

#### ERROR (Bidirectional)
```json
{
    "type": "ERROR",
    "payload": {
        "code": "INVALID_COMPONENT",
        "message": "Component with id 'xyz' not found"
    }
}
```

---

## Bootstrap HTML

### Struktura
```html
<!DOCTYPE html>
<html lang="pl">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Streaming Frontend</title>
    <style>
        /* Minimalne style reset */
        * { margin: 0; padding: 0; box-sizing: border-box; }
    </style>
</head>
<body>
    <div id="app"></div>
    <script>
        // WebSocket connection
        // Component renderer
        // Event handlers
    </script>
</body>
</html>
```

### Klient JS (~3KB)

**Główne moduły:**

1. **WebSocket Client**
```javascript
class WSClient {
    constructor(url) {
        this.ws = new WebSocket(url);
        this.handlers = {};
    }
    
    on(type, handler) {
        this.handlers[type] = handler;
    }
    
    send(type, payload) {
        this.ws.send(JSON.stringify({ type, payload }));
    }
}
```

2. **Component Renderer**
```javascript
class ComponentRenderer {
    render(component) {
        const el = document.createElement(component.tag);
        el.id = component.id;
        // Apply classes, attributes, content, events
        return el;
    }
    
    update(id, updates) {
        const el = document.getElementById(id);
        // Apply updates to existing element
    }
    
    remove(id) {
        const el = document.getElementById(id);
        el?.remove();
    }
}
```

3. **Event Handler**
```javascript
function setupEventListeners(client) {
    document.addEventListener('click', (e) => {
        const componentId = e.target.id;
        if (componentId) {
            client.send('USER_ACTION', {
                componentId,
                action: 'click',
                data: {}
            });
        }
    });
}
```

---

## Struktura Katalogów Projektu

```
cpp_backend/
├── .kilocode/
│   └── rules/
│       └── memory-bank/
│           ├── brief.md
│           ├── product.md
│           ├── context.md
│           ├── architecture.md
│           └── tech.md
├── src/
│   ├── main.c                 # Punkt wejścia
│   ├── config.h               # Konfiguracja (porty, etc.)
│   ├── http/
│   │   ├── http_server.h
│   │   ├── http_server.c
│   │   ├── request.h
│   │   ├── request.c
│   │   ├── response.h
│   │   └── response.c
│   ├── ws/
│   │   ├── ws_server.h
│   │   ├── ws_server.c
│   │   ├── frame.h
│   │   ├── frame.c
│   │   ├── client.h
│   │   └── client.c
│   ├── components/
│   │   ├── registry.h
│   │   ├── registry.c
│   │   ├── component.h
│   │   ├── component.c
│   │   ├── json_utils.h
│   │   └── json_utils.c
│   ├── router/
│   │   ├── router.h
│   │   ├── router.c
│   │   ├── actions.h
│   │   └── actions.c
│   └── utils/
│       ├── string_utils.h
│       ├── string_utils.c
│       ├── memory.h
│       └── memory.c
├── public/
│   └── bootstrap.html         # Szablon bootstrap
├── tests/
│   ├── test_http.c
│   ├── test_ws.c
│   └── test_components.c
├── Makefile
├── README.md
└── .gitignore
```

---

## Przepływ Danych

### 1. Inicjalizacja Połączenia
```
1. Browser: GET / → HTTP Server
2. HTTP Server: bootstrap HTML → Browser
3. Browser: Wykonuje JS, łączy się przez WS
4. WS Server: HELLO → Browser
5. WS Server: LOAD_COMPONENT (container) → Browser
6. WS Server: LOAD_COMPONENT (children) → Browser
```

### 2. Interakcja Użytkownika
```
1. Browser: USER_ACTION (click) → WS Server
2. Router: Przetwarza akcję, aktualizuje stan
3. Component Registry: Generuje nowe komponenty
4. WS Server: UPDATE_COMPONENT/LOAD_COMPONENT → Browser
5. Browser: Aktualizuje DOM
```

---

## Kluczowe Decyzje Architektoniczne

### 1. Brak zewnętrznych bibliotek WebSocket
**Decyzja:** Własna implementacja WebSocket over TCP sockets
**Uzasadnienie:**
- Cel edukacyjny - zrozumienie protokołu
- Minimalizm zależności
- Pełna kontrol nad implementacją

### 2. JSON jako format komunikatów
**Decyzja:** Użycie JSON (z biblioteką cJSON lub własnym parserem)
**Uzasadnienie:**
- Czytelność i łatwość debugowania
- Natywna obsługa w JavaScript
- Łatwość rozszerzania protokołu

### 3. Single-threaded Event Loop
**Decyzja:** Jeden wątek z pętlą zdarzeń (select/poll/epoll)
**Uzasadnienie:**
- Prostota implementacji
- Wystarczająca wydajność dla PoC
- Brak problemów współbieżności

### 4. Server-side Rendering Logic
**Decyzja:** Serwer decyduje co renderować, klient tylko wykonuje
**Uzasadnienie:**
- Server-driven architecture
- Minimalna logika po stronie klienta
- Łatwość zarządzania stanem

---

## Wzorce Projektowe

### 1. Registry Pattern
Używany w Component Registry - centralne miejsce przechowywania i zarządzania komponentami.

### 2. Observer Pattern  
Klient nasłuchuje komunikatów WS i reaguje na nie (renderowanie komponentów).

### 3. Command Pattern
Komunikaty `USER_ACTION` są komendami wysyłanymi do serwera.

### 4. Strategy Pattern
Router używa różnych strategii obsługi akcji w zależności od typu.

---

## Ścieżki Implementacji (Critical Paths)

### Ścieżka 1: Bootstrap
```
main.c → http_server_init → http_server_listen 
→ http_handle_request → http_send_bootstrap
```

### Ścieżka 2: WebSocket Handshake
```
http_handle_request (upgrade) → ws_perform_handshake 
→ ws_client_register
```

### Ścieżka 3: Odbiór Komunikatu
```
ws_frame_receive → ws_on_message → json_parse 
→ router_handle → component_to_json → ws_send
```

### Ścieżka 4: Renderowanie Komponentu
```
ws_receive (LOAD_COMPONENT) → component_renderer.render 
→ DOM.appendChild