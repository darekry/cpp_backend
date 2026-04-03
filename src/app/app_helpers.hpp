// src/app/app_helpers.hpp
#pragma once

#include "app_api.h"
#include "../ws/connection.hpp"
#include "../ws/ssl_connection.hpp"
#include "../ui/element.hpp"
#include "../ui/update.hpp"
#include "../binary/message_builders.hpp"
#include "../binary/user_action.hpp"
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

// Helper to update text by numeric_id - works with both TLS and non-TLS
// v1.5: Use numeric_id instead of string id
inline void update_text(app_context_t* ctx, uint32_t numeric_id, const char* text) {
    auto msg = binary::build_update_component_text(numeric_id, text);
    send_binary(ctx, msg);
}

// Helper to update value by numeric_id - works with both TLS and non-TLS
// For input elements, use this instead of update_text() to update the visible value
inline void update_value(app_context_t* ctx, uint32_t numeric_id, const char* value) {
    auto msg = binary::build_update_component_value_string(numeric_id, value);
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

// =============================================================================
// USER_ACTION data parsing helpers - Binary First principle
// =============================================================================

// Convenience wrappers: parse binary ValueMap + extract value
// These follow the "Binary First" principle - no JSON parsing!

/// Extract bool value from binary action data (e.g., checkbox "checked")
inline bool get_action_bool(const char* data, const char* key, bool default_val = false) {
    ValueMap map = parse_action_data_binary(data);
    return get_map_bool(map, key, default_val);
}

/// Extract int32 value from binary action data (e.g., select "selectedIndex")
inline int32_t get_action_int32(const char* data, const char* key, int32_t default_val = 0) {
    ValueMap map = parse_action_data_binary(data);
    return get_map_int32(map, key, default_val);
}

/// Extract float64 value from binary action data (e.g., range "valueAsNumber")
inline double get_action_float64(const char* data, const char* key, double default_val = 0.0) {
    ValueMap map = parse_action_data_binary(data);
    return get_map_float64(map, key, default_val);
}

/// Extract string value from binary action data (e.g., input "value")
inline std::string get_action_string(const char* data, const char* key, const std::string& default_val = "") {
    ValueMap map = parse_action_data_binary(data);
    return get_map_string(map, key, default_val);
}

} // namespace app
} // namespace streaming