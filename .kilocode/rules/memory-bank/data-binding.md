# Data Binding: Praktyczny Przewodnik

## Wersja: 1.1 (API v1.5 - numeric_id)
## Data: 2026-04-02

---

## Szybkie Aktualizacje przez `data-id`

Atrybut `data-id` wiąże element z numerycznym ID dla szybkich aktualizacji przez `DATA_UPDATE`:

```cpp
// Tworzenie elementu z data-id
app::send_element(ctx, ui::elements::button("counter-btn")
    .numeric_id(1)          // API v1.5: numeric_id dla routingu akcji
    .text("Count: 0")
    .attr("data-id", "0")   // Rejestracja bindingu dla DATA_UPDATE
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

## Obsługa Akcji w `app_handle_action` (API v1.5)

Parametr `action` jest typu `uint8_t` (enum `app_action_t`):

```cpp
void app_handle_action(app_context_t* ctx, app_state_t state,
                      uint32_t numeric_id, uint8_t action,
                      const char* data) {
    // Szybki routing przez switch
    switch (numeric_id) {
        case 1:  // Button click
            if (action == APP_ACTION_CLICK) { /* ... */ }
            break;
        case 2:  // Input change
            if (action == APP_ACTION_INPUT) { /* ... */ }
            break;
        case 3:  // Keyboard
            if (action == APP_ACTION_KEYDOWN) { /* ... */ }
            break;
    }
}
```

### Kody akcji (app_action_t):

| Akcja | Kod | Opis |
|-------|-----|------|
| `APP_ACTION_CLICK` | 0x01 | Kliknięcie |
| `APP_ACTION_INPUT` | 0x02 | Zmiana wartości input |
| `APP_ACTION_CHANGE` | 0x03 | Zmiana (checkbox, select) |
| `APP_ACTION_FOCUS` | 0x04 | Fokus |
| `APP_ACTION_BLUR` | 0x05 | Utrata fokusa |
| `APP_ACTION_SUBMIT` | 0x06 | Wysłanie formularza |
| `APP_ACTION_KEYDOWN` | 0x07 | Wciśnięcie klawisza |
| `APP_ACTION_KEYUP` | 0x08 | Puszczenie klawisza |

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