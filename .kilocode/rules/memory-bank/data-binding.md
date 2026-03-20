# Data Binding: Praktyczny Przewodnik

## Szybkie Aktualizacje przez `data-id`

Atrybut `data-id` wiąże element z numerycznym ID dla szybkich aktualizacji przez `DATA_UPDATE`:

```cpp
// Tworzenie elementu z data-id
app::send_element(ctx, ui::elements::button("counter-btn")
    .text("Count: 0")
    .attr("data-id", "0")   // Rejestracja bindingu
    .on("click"));

// Szybka aktualizacja wartości
app::send_data_update_int32(ctx, 0, new_value);
```

## Aktualizacja Tekstu przez `UPDATE_COMPONENT`

Do aktualizacji tekstu elementu użyj `app::update_text()`:

```cpp
app::update_text(ctx, "element-id", "Nowy tekst");
```

## Rejestracja Zdarzeń

Metoda `.on(event_type)` rejestruje zdarzenie:

```cpp
// Button z kliknięciem
.on("click")

// Input z input i keydown
.on("input")
.on("keydown")
```

## Obsługa Akcji w `app_handle_action`

```cpp
void app_handle_action(app_context_t* ctx, app_state_t state,
                      const char* component_id, const char* action,
                      const char* data) {
    // Kliknięcie
    if (strcmp(action, "click") == 0) { /* ... */ }
    
    // Zmiana inputu - data zawiera {value: "..."}
    if (strcmp(action, "input") == 0) { /* ... */ }
    
    // Klawisz - data zawiera {key: "Enter", code: "Enter", ...}
    if (strcmp(action, "keydown") == 0) { /* ... */ }
}
```

## Helper Functions

```cpp
// Plik: src/app/app_helpers.hpp
app::send_element(ctx, elem);           // Wyślij element
app::update_text(ctx, id, text);        // Zaktualizuj tekst
app::send_data_update_int32(ctx, 0, 42); // DATA_UPDATE
```

## Przykłady w Kodzie

- **Counter z data-id**: [`src/apps/default_app.cpp:60-94`](src/apps/default_app.cpp:60)
- **Echo input**: [`src/apps/default_app.cpp:118-179`](src/apps/default_app.cpp:118)
- **Chat z keydown**: [`src/apps/chat_app.cpp`](src/apps/chat_app.cpp)