#ifndef WS_CONNECTION_HPP
#define WS_CONNECTION_HPP

// Backward-compatible type alias for non-TLS WebSocket connection
// All implementation is now in basic_connection.hpp

#include "basic_connection.hpp"

// Forward declaration
namespace streaming {
namespace ws {
    class server;
}
}

namespace streaming {
namespace ws {

// Type alias for backward compatibility
// Uses basic_connection with plain TCP socket
using connection = basic_connection<asio::ip::tcp::socket, server>;

} // namespace ws
} // namespace streaming

#endif // WS_CONNECTION_HPP