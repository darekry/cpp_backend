#ifndef WS_SSL_CONNECTION_HPP
#define WS_SSL_CONNECTION_HPP

// Backward-compatible type alias for TLS WebSocket connection
// All implementation is now in basic_connection.hpp

#include "basic_connection.hpp"

// Forward declaration
namespace streaming {
namespace ws {
    class ssl_server;
}
}

namespace streaming {
namespace ws {

// Type alias for backward compatibility
// Uses basic_connection with SSL stream
using ssl_connection = basic_connection<asio::ssl::stream<asio::ip::tcp::socket>, ssl_server>;

} // namespace ws
} // namespace streaming

#endif // WS_SSL_CONNECTION_HPP