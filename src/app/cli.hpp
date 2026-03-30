#pragma once

#include <string>

namespace streaming {
namespace cli {

struct options {
    std::string app_path = "./apps/default.so";  // Default app path
    int port = 8089;                               // WebSocket port
    int threads = 0;                               // IO threads (0 = auto = hardware_concurrency)
    bool show_help = false;
};

// Parse command line arguments
// Returns false if --help or error
bool parse(int argc, char* argv[], options& opts);

// Print usage
void print_usage(const char* program_name);

} // namespace cli
} // namespace streaming