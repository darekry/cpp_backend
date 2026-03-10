// src/app/app_helpers.hpp
#pragma once

#include "app_api.h"
#include "../ws/connection.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include <memory>

namespace streaming {
namespace app {

// Helper to get connection from context
inline std::shared_ptr<ws::connection> get_connection(app_context_t* ctx) {
    return *static_cast<std::shared_ptr<ws::connection>*>(ctx->connection);
}

// Helper to send UI element
// Takes const reference to work with fluent API chaining
inline void send_element(app_context_t* ctx, const ui::element& elem) {
    auto conn = get_connection(ctx);
    elem.send(conn);
}

// Helper to update text
inline void update_text(app_context_t* ctx, const char* id, const char* text) {
    auto conn = get_connection(ctx);
    ui::update_text(conn, id, text);
}

} // namespace app
} // namespace streaming