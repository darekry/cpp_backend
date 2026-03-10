#pragma once

#include "app_api.h"
#include <string>
#include <memory>

namespace streaming {
namespace app {

// Loaded app info (SINGLE INSTANCE)
struct loaded_app {
    void* handle;           // dlopen handle
    app_vtable_t vtable;    // Function pointers
    std::string path;       // Path to .so file
    std::string name;       // App name from app_get_name()
};

// App loader - handles dlopen/dlsym for single app
class app_loader {
public:
    ~app_loader();
    
    // Load single .so file
    // Returns nullptr on failure (check last_error())
    std::unique_ptr<loaded_app> load(const std::string& path);
    
    // Get last error message
    const std::string& last_error() const { return last_error_; }
    
private:
    bool load_symbols(loaded_app* app);
    std::string last_error_;
};

} // namespace app
} // namespace streaming