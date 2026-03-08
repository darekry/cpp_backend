#include "demo.hpp"
#include <iostream>

namespace streaming {
namespace demo {

demo_registry& demo_registry::instance() {
    static demo_registry instance;
    return instance;
}

void demo_registry::register_demo(std::unique_ptr<demo_base> demo) {
    if (!demo) {
        std::cerr << "Warning: Attempted to register null demo" << std::endl;
        return;
    }
    
    std::string name = demo->name();
    std::cout << "Registering demo: " << name << std::endl;
    demos_[name] = std::move(demo);
}

demo_base* demo_registry::get(const std::string& name) {
    auto it = demos_.find(name);
    if (it != demos_.end()) {
        return it->second.get();
    }
    return nullptr;
}

std::vector<std::string> demo_registry::list() const {
    std::vector<std::string> result;
    for (const auto& [name, demo] : demos_) {
        result.push_back(name);
    }
    return result;
}

} // namespace demo
} // namespace streaming