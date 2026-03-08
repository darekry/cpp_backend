# Brief: Streaming Frontend Framework

## Opis Projektu
Proof of Concept (PoC) edukacyjnego frameworku webowego z architekturą "streaming frontend", gdzie interfejs użytkownika jest budowany dynamicznie na kliencie na podstawie komponentów przesyłanych przez WebSocket z serwera C++.

## Główne Cele

### Cel Główny
Zbudować minimalistyczny system, który demonstruje alternatywne podejście do budowy aplikacji webowych - zamiast wysyłać kompletny HTML/CSS/JS przy każdym żądaniu, serwer wysyła minimalny bootstrap, a następnie streamingowo dostarcza komponenty UI przez WebSocket.

### Cele Szczegółowe
1. **Minimalizm backendu** - C++17 z ASIO, bez nadmiarowych abstrakcji
2. **Efektywność transmisji** - tylko niezbędne dane przesyłane przez WS
3. **Dynamiczne budowanie UI** - frontend tworzony na żądanie
4. **Modularność** - oddzielne moduły dla HTTP, WebSocket, Component Registry

## Zakres Projektu
- Serwer HTTP obsługujący żądania bootstrap
- Serwer WebSocket do komunikacji dwukierunkowej
- Rejestr komponentów (Component Registry)
- Minimalny klient JS obsługujący komunikaty WS
- Protokół komunikacji oparty na JSON

## Kryteria Sukcesu
- [x] Serwer HTTP serwuje minimalny bootstrap HTML
- [x] Połączenie WebSocket nawiązywane automatycznie
- [x] Komponenty przesyłane i renderowane dynamicznie
- [x] Komunikacja dwukierunkowa (klient ↔ serwer)
- [x] Kod backendu czytelny i modularny

## Ograniczenia
- Projekt edukacyjny - nie przeznaczony do produkcji
- Brak zaawansowanych funkcji (autentykacja, autoryzacja)
- Minimalne zależności zewnętrzne
- Brak obsługi starszych przeglądarek

## Status
🟢 Implementacja zakończona