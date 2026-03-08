#ifndef STREAMING_COUNTER_DEMO_HPP
#define STREAMING_COUNTER_DEMO_HPP

#include "demo.hpp"

namespace streaming {
namespace demo {

class counter_demo : public demo_base {
public:
    std::string name() const override;
    void init_ui(std::shared_ptr<ws::connection> conn, demo_state& state) override;
    void handle_action(
        std::shared_ptr<ws::connection> conn,
        demo_state& state,
        const std::string& component_id,
        const std::string& action,
        const std::string& data
    ) override;
};

} // namespace demo
} // namespace streaming

#endif // STREAMING_COUNTER_DEMO_HPP