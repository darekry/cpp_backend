#ifndef COMPONENT_HPP
#define COMPONENT_HPP

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace streaming {
namespace components {

// Struktura komponentu UI
struct component {
    std::string id;                              // Unikalny identyfikator
    std::string tag;                             // Tag HTML (div, span, button, etc.)
    std::string parent_id;                       // ID rodzica (pusty dla root)
    std::vector<std::string> classes;            // Klasy CSS
    std::string style;                           // Inline style
    std::string text_content;                    // Treść tekstowa
    std::string inner_html;                      // Wewnętrzny HTML
    std::unordered_map<std::string, std::string> attributes;  // Atrybuty HTML
    std::vector<std::string> events;             // Obsługiwane zdarzenia
    
    component() = default;
    component(const std::string& id, const std::string& tag)
        : id(id), tag(tag) {}
};

// Tworzenie komunikatów JSON
class message_builder {
public:
    // HELLO message
    static std::string hello(const std::string& session_id, const std::string& version = "1.0.0");
    
    // LOAD_COMPONENT message
    static std::string load_component(const component& comp);
    
    // UPDATE_COMPONENT message
    static std::string update_component(const std::string& id, const std::unordered_map<std::string, std::string>& updates);
    
    // REMOVE_COMPONENT message
    static std::string remove_component(const std::string& id);
    
    // DATA_UPDATE message
    static std::string data_update(const std::string& key, const std::string& value);
    
    // ERROR message
    static std::string error(const std::string& code, const std::string& message);
};

} // namespace components
} // namespace streaming

#endif // COMPONENT_HPP