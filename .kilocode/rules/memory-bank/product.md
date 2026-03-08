# Product: Streaming Frontend Framework

## Dlaczego ten projekt istnieje

### Problem
Tradycyjne aplikacje webowe opierają się na modelu, gdzie:
1. Serwer wysyła kompletny HTML przy każdym żądaniu
2. Frameworki SPA (React, Vue, Angular) wysyłają duże bundle JavaScript
3. Hydration po stronie klienta zużywa zasoby
4. Komunikacja klient-serwer jest asynchroniczna i oddzielona od renderowania

### Rozwiązanie
Streaming Frontend Framework proponuje alternatywne podejście:
1. **Minimalny bootstrap** - serwer wysyła tylko tiny HTML z podstawowym JS
2. **Streaming UI** - komponenty przesyłane dynamicznie przez WebSocket
3. **Server-driven UI** - serwer kontroluje co i kiedy renderować
4. **Efektywna komunikacja** - pojedyncze połączenie WS zamiast wielu żądań HTTP

## Problemy, które rozwiązuje

### 1. Overkill w prostych aplikacjach
Dla prostych aplikacji, pełne frameworki SPA są nadmiarowe. Ten projekt pokazuje, że można zbudować dynamiczny interfejs bez setek KB JavaScript.

### 2. Edukacja i zrozumienie
Projekt ma wartość edukacyjną - pomaga zrozumieć:
- Jak działają protokoły HTTP i WebSocket
- Jak budować serwery w C/C++
- Jak działa rendering DOM
- Jak projektować protokoły komunikacyjne

### 3. Server-Driven Architecture
Demonstruje podejście gdzie serwer "steruje" interfejsem - popularne w nowoczesnych architekturach (np. Phoenix LiveView, LiveWire).

## Jak to działa

### Przepływ użytkownika
```
1. Użytkownik otwiera URL w przeglądarce
2. Serwer HTTP wysyła minimalny bootstrap HTML (~2KB)
3. Bootstrap automatycznie łączy się przez WebSocket
4. Serwer wysyła komponenty UI przez WS
5. Klient renderuje komponenty dynamicznie
6. Akcje użytkownika przesyłane przez WS do serwera
7. Serwer aktualizuje stan i wysyła nowe komponenty
```

### Model komunikacji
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
   |<--- DATA_UPDATE --------|
   |<--- LOAD_COMPONENT -----|
```

## Cele User Experience

### Szybkość początkowego ładowania
- Bootstrap HTML < 5KB
- First Paint < 100ms
- Time to Interactive < 500ms

### Płynność interakcji
- Komunikaty WS < 50ms latency
- Aktualizacje UI natychmiastowe
- Brak przeładowań strony

### Prostota developmentu
- Jasny podział odpowiedzialności
- Czytelny kod backendu
- Minimalna ilość kodu frontend

## Grupa docelowa
- Studenci uczący się programowania webowego
- Programiści C++ chcący zrozumieć web development
- Osoby zainteresowane alternatywnymi architekturami webowymi
- Twórcy oprogramowania edukacyjnego

## Wartość edukacyjna
Ten projekt uczy:
1. **Low-level networking** - sockets, protokoły
2. **C/C++ programming** - modularny kod, zarządzanie pamięcią
3. **Protocol design** - projektowanie formatów komunikatów
4. **Frontend fundamentals** - DOM API, WebSocket API
5. **System architecture** - jak komponenty współpracują