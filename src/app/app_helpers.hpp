// src/app/app_helpers.hpp
#pragma once

#include "app_api.h"
#include "../ws/connection.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include "../binary/message_builders.hpp"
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

// Helper to send DATA_UPDATE for int32 value
// data_id: uint16 identifier registered via data-id attribute
// value: int32 value to send
inline void send_data_update_int32(app_context_t* ctx, uint16_t data_id, int32_t value) {
    auto conn = get_connection(ctx);
    auto msg = binary::build_data_update_int32(data_id, value);
    conn->send_binary(msg);
}

// Helper to send DATA_UPDATE for uint32 value
inline void send_data_update_uint32(app_context_t* ctx, uint16_t data_id, uint32_t value) {
    auto conn = get_connection(ctx);
    auto msg = binary::build_data_update_uint32(data_id, value);
    conn->send_binary(msg);
}

// Helper to send DATA_UPDATE for float64 value
inline void send_data_update_float64(app_context_t* ctx, uint16_t data_id, double value) {
    auto conn = get_connection(ctx);
    auto msg = binary::build_data_update_float64(data_id, value);
    conn->send_binary(msg);
}

} // namespace app
} // namespace streaming