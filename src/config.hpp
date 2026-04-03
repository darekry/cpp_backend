#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>

namespace streaming {

// WebSocket port - 8089 chosen to avoid conflicts with common HTTP ports (80, 8080, 3000)
constexpr int WS_PORT = 8089;

// Resource limits tuned for PoC - sufficient for demo, not production scale
constexpr size_t MAX_MESSAGE_SIZE = 65536; // 64KB - WebSocket spec allows larger, but JSON rarely needs it
constexpr size_t BUFFER_SIZE = 4096;       // 4KB buffer fits most control frames and small messages

// Protocol version for client compatibility checking
constexpr const char* PROTOCOL_VERSION = "1.0.0";

} // namespace streaming

#endif // CONFIG_HPP