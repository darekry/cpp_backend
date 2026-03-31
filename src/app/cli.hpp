#pragma once

#include <string>

namespace streaming {
namespace cli {

struct options {
    std::string app_path = "./apps/default.so";  // Default app path
    int port = 8089;                               // WebSocket port
    int threads = 0;                               // IO threads (0 = auto = hardware_concurrency)
    
    // TLS options
    bool tls_enabled = false;                      // Enable TLS/WSS
    std::string cert_path = "./certs/server.crt"; // TLS certificate path
    std::string key_path = "./certs/server.key";  // TLS private key path
    
    bool show_help = false;
};

// Parse command line arguments
// Returns false if --help or error
bool parse(int argc, char* argv[], options& opts);

// Print usage
void print_usage(const char* program_name);

} // namespace cli
} // namespace streaming