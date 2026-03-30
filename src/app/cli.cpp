#include "cli.hpp"
#include <iostream>
#include <cstring>

namespace streaming {
namespace cli {

bool parse(int argc, char* argv[], options& opts) {
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            opts.show_help = true;
            return true;
        }
        else if (strcmp(arg, "--app") == 0 || strcmp(arg, "-a") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "Error: --app requires a path argument" << std::endl;
                return false;
            }
            opts.app_path = argv[++i];
        }
        else if (strcmp(arg, "--port") == 0 || strcmp(arg, "-p") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "Error: --port requires a number argument" << std::endl;
                return false;
            }
            opts.port = std::stoi(argv[++i]);
        }
        else if (strcmp(arg, "--threads") == 0 || strcmp(arg, "-t") == 0) {
            if (i + 1 >= argc) {
                std::cerr << "Error: --threads requires a number argument" << std::endl;
                return false;
            }
            opts.threads = std::stoi(argv[++i]);
        }
        else {
            std::cerr << "Unknown argument: " << arg << std::endl;
            return false;
        }
    }
    return true;
}

void print_usage(const char* program_name) {
    std::cout << "Usage: " << program_name << " [OPTIONS]\n\n"
              << "Options:\n"
              << "  -a, --app <path>     Path to app .so (default: ./apps/default.so)\n"
              << "  -p, --port <number>  WebSocket port (default: 8089)\n"
              << "  -t, --threads <num>  IO threads (default: auto = hardware_concurrency)\n"
              << "  -h, --help           Show this help\n\n"
              << "Examples:\n"
              << "  " << program_name << "\n"
              << "  " << program_name << " --app ./my_app.so\n"
              << "  " << program_name << " --port 9000 --threads 4\n";
}

} // namespace cli
} // namespace streaming