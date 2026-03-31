// src/app/app_helpers.hpp
#pragma once

#include "app_api.h"
#include "../ws/connection.hpp"
#include "../ws/ssl_connection.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include "../binary/message_builders.hpp"
#include <memory>

namespace streaming {
namespace app {

// Helper to get non-TLS connection from context
inline std::shared_ptr<ws::connection> get_connection(app_context_t* ctx) {
    return *static_cast<std::shared_ptr<ws::connection>*>(ctx->connection);
}

// Helper to get TLS connection from context
inline std::shared_ptr<ws::ssl_connection> get_ssl_connection(app_context_t* ctx) {
    return *static_cast<std::shared_ptr<ws::ssl_connection>*>(ctx->connection);
}

// Helper to check if connection is TLS
inline bool is_tls_connection(app_context_t* ctx) {
    return ctx->is_tls_connection;
}

// =============================================================================
// Core send function - checks TLS once, all other functions use this
// =============================================================================

// Generic helper to send any binary message - transparent TLS/non-TLS
// This is the ONLY function that checks is_tls_connection
inline void send_binary(app_context_t* ctx, const std::vector<uint8_t>& msg) {
    if (ctx->is_tls_connection) {
        auto conn = get_ssl_connection(ctx);
        conn->send_binary(msg);
    } else {
        auto conn = get_connection(ctx);
        conn->send_binary(msg);
    }
}

// =============================================================================
// Convenience functions - build message and send via send_binary()
// =============================================================================

// Helper to send UI element - works with both TLS and non-TLS
inline void send_element(app_context_t* ctx, const ui::element& elem) {
    auto msg = binary::build_load_component(elem.get_component());
    send_binary(ctx, msg);
}

// Helper to update text - works with both TLS and non-TLS
inline void update_text(app_context_t* ctx, const char* id, const char* text) {
    auto msg = binary::build_update_component_text(id, text);
    send_binary(ctx, msg);
}

// Helper to send DATA_UPDATE for int32 value - works with both TLS and non-TLS
inline void send_data_update_int32(app_context_t* ctx, uint16_t data_id, int32_t value) {
    auto msg = binary::build_data_update_int32(data_id, value);
    send_binary(ctx, msg);
}

// Helper to send DATA_UPDATE for uint32 value - works with both TLS and non-TLS
inline void send_data_update_uint32(app_context_t* ctx, uint16_t data_id, uint32_t value) {
    auto msg = binary::build_data_update_uint32(data_id, value);
    send_binary(ctx, msg);
}

// Helper to send DATA_UPDATE for float64 value - works with both TLS and non-TLS
inline void send_data_update_float64(app_context_t* ctx, uint16_t data_id, double value) {
    auto msg = binary::build_data_update_float64(data_id, value);
    send_binary(ctx, msg);
}

} // namespace app
} // namespace streaming