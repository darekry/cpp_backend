#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>

namespace streaming {

// Porty
constexpr int WS_PORT = 8089;

// Limity
constexpr size_t MAX_CLIENTS = 100;
constexpr size_t MAX_MESSAGE_SIZE = 65536;
constexpr size_t BUFFER_SIZE = 4096;

// Timeout (w sekundach)
constexpr int CONNECTION_TIMEOUT = 30;
constexpr int KEEPALIVE_INTERVAL = 10;

// Wersja protokołu
const std::string PROTOCOL_VERSION = "1.0.0";

} // namespace streaming

#endif // CONFIG_HPP