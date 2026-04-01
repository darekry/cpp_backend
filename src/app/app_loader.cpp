#include "app_loader.hpp"
#include <dlfcn.h>
#include <iostream>

namespace streaming {
namespace app {

app_loader::~app_loader() = default;

std::unique_ptr<loaded_app> app_loader::load(const std::string& path) {
    // Open shared library
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        last_error_ = "dlopen failed: " + std::string(dlerror());
        std::cerr << "[app_loader] " << last_error_ << std::endl;
        return nullptr;
    }
    
    auto app = std::make_unique<loaded_app>();
    app->handle = handle;
    app->path = path;
    
    if (!load_symbols(app.get())) {
        dlclose(handle);
        return nullptr;
    }
    
    // Get app name
    app->name = app->vtable.get_name();
    
    // Check API version
    uint32_t version = app->vtable.get_api_version();
    if ((version >> 16) != APP_API_VERSION_MAJOR) {
        last_error_ = "API version mismatch: expected " + 
                      std::to_string(APP_API_VERSION_MAJOR) + 
                      ", got " + std::to_string(version >> 16);
        std::cerr << "[app_loader] " << last_error_ << std::endl;
        dlclose(handle);
        return nullptr;
    }
    
    std::cout << "[app_loader] Loaded app '" << app->name 
              << "' from " << path << std::endl;
    
    return app;
}

bool app_loader::load_symbols(loaded_app* app) {
    #define LOAD_SYMBOL(name, type) \
        app->vtable.name = (type)dlsym(app->handle, "app_" #name); \
        if (!app->vtable.name) { \
            last_error_ = "Missing symbol: app_" #name; \
            std::cerr << "[app_loader] " << last_error_ << std::endl; \
            return false; \
        }
    
    LOAD_SYMBOL(get_name, const char* (*)(void));
    LOAD_SYMBOL(get_api_version, uint32_t (*)(void));
    LOAD_SYMBOL(create_state, app_state_t (*)(void));
    LOAD_SYMBOL(destroy_state, void (*)(app_state_t));
    LOAD_SYMBOL(init_ui, void (*)(app_context_t*, app_state_t));
    LOAD_SYMBOL(handle_action, void (*)(app_context_t*, app_state_t,
                                         const char*, uint32_t, uint8_t, const char*));
    
    #undef LOAD_SYMBOL
    return true;
}

} // namespace app
} // namespace streaming