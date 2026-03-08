#include "component.hpp"
#include <cjson/cJSON.h>
#include <cstdlib>
#include <random>

namespace streaming {
namespace components {

// Helper: Generate random session ID
static std::string generate_session_id() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 15);
    
    const char* hex = "0123456789abcdef";
    std::string result;
    result.reserve(16);
    
    for (int i = 0; i < 16; ++i) {
        result += hex[dis(gen)];
    }
    return result;
}

// message_builder implementation

std::string message_builder::hello(const std::string& session_id, const std::string& version) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "HELLO");
    
    cJSON* payload = cJSON_CreateObject();
    std::string sid = session_id.empty() ? generate_session_id() : session_id;
    cJSON_AddStringToObject(payload, "sessionId", sid.c_str());
    cJSON_AddStringToObject(payload, "version", version.c_str());
    cJSON_AddItemToObject(root, "payload", payload);
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    free(json_str);
    cJSON_Delete(root);
    
    return result;
}

std::string message_builder::load_component(const component& comp) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "LOAD_COMPONENT");
    
    cJSON* payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "id", comp.id.c_str());
    cJSON_AddStringToObject(payload, "tag", comp.tag.c_str());
    
    if (!comp.parent_id.empty()) {
        cJSON_AddStringToObject(payload, "parentId", comp.parent_id.c_str());
    }
    
    // Classes
    if (!comp.classes.empty()) {
        cJSON* classes_arr = cJSON_CreateArray();
        for (const auto& cls : comp.classes) {
            cJSON_AddItemToArray(classes_arr, cJSON_CreateString(cls.c_str()));
        }
        cJSON_AddItemToObject(payload, "classes", classes_arr);
    }
    
    // Text content
    if (!comp.text_content.empty()) {
        cJSON_AddStringToObject(payload, "textContent", comp.text_content.c_str());
    }
    
    // Style
    if (!comp.style.empty()) {
        cJSON_AddStringToObject(payload, "style", comp.style.c_str());
    }
    
    // Inner HTML
    if (!comp.inner_html.empty()) {
        cJSON_AddStringToObject(payload, "innerHTML", comp.inner_html.c_str());
    }
    
    // Attributes
    if (!comp.attributes.empty()) {
        cJSON* attrs = cJSON_CreateObject();
        for (const auto& [key, value] : comp.attributes) {
            cJSON_AddStringToObject(attrs, key.c_str(), value.c_str());
        }
        cJSON_AddItemToObject(payload, "attributes", attrs);
    }
    
    // Events
    if (!comp.events.empty()) {
        cJSON* events_arr = cJSON_CreateArray();
        for (const auto& evt : comp.events) {
            cJSON_AddItemToArray(events_arr, cJSON_CreateString(evt.c_str()));
        }
        cJSON_AddItemToObject(payload, "events", events_arr);
    }
    
    cJSON_AddItemToObject(root, "payload", payload);
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    free(json_str);
    cJSON_Delete(root);
    
    return result;
}

std::string message_builder::update_component(const std::string& id, 
                                               const std::unordered_map<std::string, std::string>& updates) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "UPDATE_COMPONENT");
    
    cJSON* payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "id", id.c_str());
    
    cJSON* updates_obj = cJSON_CreateObject();
    for (const auto& [key, value] : updates) {
        cJSON_AddStringToObject(updates_obj, key.c_str(), value.c_str());
    }
    cJSON_AddItemToObject(payload, "updates", updates_obj);
    cJSON_AddItemToObject(root, "payload", payload);
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    free(json_str);
    cJSON_Delete(root);
    
    return result;
}

std::string message_builder::remove_component(const std::string& id) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "REMOVE_COMPONENT");
    
    cJSON* payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "id", id.c_str());
    cJSON_AddItemToObject(root, "payload", payload);
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    free(json_str);
    cJSON_Delete(root);
    
    return result;
}

std::string message_builder::data_update(const std::string& key, const std::string& value) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "DATA_UPDATE");
    
    cJSON* payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "key", key.c_str());
    cJSON_AddStringToObject(payload, "value", value.c_str());
    cJSON_AddItemToObject(root, "payload", payload);
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    free(json_str);
    cJSON_Delete(root);
    
    return result;
}

std::string message_builder::error(const std::string& code, const std::string& message) {
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "ERROR");
    
    cJSON* payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "code", code.c_str());
    cJSON_AddStringToObject(payload, "message", message.c_str());
    cJSON_AddItemToObject(root, "payload", payload);
    
    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    free(json_str);
    cJSON_Delete(root);
    
    return result;
}

} // namespace components
} // namespace streaming