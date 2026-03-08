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

// Stan sesji demo (per połączenie)
struct demo_state {
    std::string demo_type = "counter";  // "echo" | "counter"
    int counter = 0;
    std::string last_input;
};

// Interfejs bazowy dla demo
class demo_base {
public:
    virtual ~demo_base() = default;
    virtual std::string name() const = 0;
    virtual void init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) = 0;
    virtual void handle_action(
        std::shared_ptr<ws::connection> conn,
        demo_state& state,
        const std::string& component_id,
        const std::string& action,
        const std::string& data
    ) = 0;
};

// Registry demo - singleton
class demo_registry {
public:
    static demo_registry& instance();
    
    void register_demo(std::unique_ptr<demo_base> demo);
    demo_base* get(const std::string& name);
    std::vector<std::string> list() const;
    
private:
    std::unordered_map<std::string, std::unique_ptr<demo_base>> demos_;
    demo_registry() = default;
    demo_registry(const demo_registry&) = delete;
    demo_registry& operator=(const demo_registry&) = delete;
};

} // namespace demo
} // namespace streaming

#endif // STREAMING_DEMO_HPP