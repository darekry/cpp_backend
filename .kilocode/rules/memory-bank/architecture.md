# Architecture: Streaming Frontend Framework

## Overview Systemu

System składa się z trzech głównych warstw:
1. **Backend (C++)** - Serwer HTTP + WebSocket + Component Registry
2. **Transport** - Protokół binarny przez WebSocket (z JSON fallback)
3. **Frontend (Vanilla JS)** - Minimalny bootstrap obsługujący komunikaty WS

---

## Diagram Architektury

```
┌─────────────────────────────────────────────────────────────────┐
│                         BROWSER (Client)                        │
│  ┌────────────────────────────────────────────────────────────┐ │
│  │  Bootstrap HTML → WS Client → Component Renderer → DOM    │ │
│  └────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────┘
                              │
                              │ WebSocket (Binary/JSON)
                              ▼
┌─────────────────────────────────────────────────────────────────┐
│                      SERVER (C++)                               │
│  ┌────────────────────────────────────────────────────────────┐ │
│  │  HTTP Server → WS Server → App Loader → App .so            │ │
│  └────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────┘
```

---

## Komponenty Backendu

### 1. WebSocket Server (`src/ws/`)
- Handshake WebSocket (upgrade z HTTP)
- Framing/deframing wiadomości (binarne i tekstowe)
- Zarządzanie połączeniami klientów
- **Template `basic_connection<SocketType, ServerType>`** - unifikacja TLS/non-TLS (od 2026-04-02)
  - `connection.hpp` - typedef: `basic_connection<TcpSocket, server>`
  - `ssl_connection.hpp` - typedef: `basic_connection<SslSocket, ssl_server>`
  - Redukcja ~2200 linii duplikowanego kodu

### 2. Binary Protocol (`src/binary/`)
- `BinaryReader` / `BinaryWriter` - serializacja binarna
- Message builders dla typów komunikatów

### 3. UI Elements (`src/ui/`)
- `ui::element` - Fluent API dla komponentów UI
- `ui::update` - Aktualizacje komponentów (update_text, update_style)

### 4. App Infrastructure (`src/app/`)
- `app_api.h` - C API dla aplikacji .so
- `app_loader` - dlopen/dlsym loader
- `cli` - parsing argumentów

---

## Typy Komunikatów

| Typ | Kierunek | Opis |
|-----|----------|------|
| `HELLO` | Server → Client | Powitanie (JSON) |
| `LOAD_JS_MODULE` | Server → Client | Kod JS (JSON) |
| `LOAD_COMPONENT` | Server → Client | Załaduj komponent (binary) |
| `UPDATE_COMPONENT` | Server → Client | Aktualizuj komponent (binary) |
| `REMOVE_COMPONENT` | Server → Client | Usuń komponent (binary) |
| `USER_ACTION` | Client → Server | Akcja użytkownika (binary) |
| `ERROR` | Bidirectional | Komunikat błędu |

---

## Przepływ Danych

### Inicjalizacja
```
1. Browser: GET / → HTTP Server → bootstrap HTML
2. Browser: WS connect → Server: HELLO (JSON, supportsBinary:true)
3. Server: LOAD_JS_MODULE (JSON, binary client code)
4. Client: eval(code), switch to binary mode
5. Server: LOAD_COMPONENT (binary) → Client render
```

### Interakcja
```
1. Browser: USER_ACTION (binary) → Server
2. App: handle_action() → aktualizacja stanu
3. Server: UPDATE_COMPONENT (binary) → Browser
```

---

## Kluczowe Decyzje Architektoniczne

| Decyzja | Wybór | Uzasadnienie |
|---------|-------|--------------|
| WebSocket | Własna implementacja | Cel edukacyjny, minimalizm |
| Format komunikatów | Binary (z JSON bootstrap) | Redukcja rozmiaru ~65% |
| Event Loop | **IO Thread Pool (ASIO)** | Wydajność wielordzeniowa, thread-safety |
| Rendering | Server-driven | Minimalna logika klienta |
| Aplikacje | .so ładowane dynamicznie | Rekompilacja bez restartu serwera |

---

## Wzorce Projektowe

- **Registry Pattern** - Component Registry
- **Observer Pattern** - Klient nasłuchuje komunikatów WS
- **Command Pattern** - USER_ACTION jako komendy
- **Strategy Pattern** - Różne handlery akcji

---

## Szczegóły implementacji

Pełne szczegóły znajdują się w:
- **Binary Protocol**: `.kilocode/rules/memory-bank/binary-protocol.md`
- **App Architecture**: `.kilocode/rules/memory-bank/app-architecture.md`
- **Source Code**: `src/` directory