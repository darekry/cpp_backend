#ifndef STREAMING_DEMO_HPP
#define STREAMING_DEMO_HPP

#include <string>
#include <memory>
#include <unordered_map>
#include <vector>
#include <functional>
#include "../ws/connection.hpp"

namespace streaming {
namespace demo {

// Per-session state - server-driven architecture requires server-side state management
struct demo_state {
    std::string demo_type = "counter";  // Active demo type - allows runtime switching
    int counter = 0;                     // Counter demo state
    std::string last_input;              // Echo demo state
};

// Abstract base for demos - strategy pattern enables pluggable demo implementations
class demo_base {
public:
    virtual ~demo_base() = default;
    virtual std::string name() const = 0;
    // init_ui builds initial component tree - called on connect and demo switch
    virtual void init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) = 0;
    // handle_action processes user interactions - component_id routes to correct handler
    virtual void handle_action(
        std::shared_ptr<ws::connection> conn,
        demo_state& state,
        const std::string& component_id,
        const std::string& action,
        const std::string& data
    ) = 0;
};

// Singleton registry - enables demo discovery and dynamic instantiation
class demo_registry {
public:
    static demo_registry& instance();
    
    void register_demo(std::unique_ptr<demo_base> demo);
    demo_base* get(const std::string& name);
    std::vector<std::string> list() const;
    
private:
    std::unordered_map<std::string, std::unique_ptr<demo_base>> demos_;
    demo_registry() = default;
    // Singleton pattern - delete copy operations
    demo_registry(const demo_registry&) = delete;
    demo_registry& operator=(const demo_registry&) = delete;
};

} // namespace demo
} // namespace streaming

#endif // STREAMING_DEMO_HPP