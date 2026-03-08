#ifndef WS_FRAME_HPP
#define WS_FRAME_HPP

#include <cstdint>
#include <vector>
#include <string>
#include <optional>

namespace streaming {
namespace ws {

// Opcode dla ramek WebSocket (RFC 6455)
enum class opcode : uint8_t {
    continuation = 0x0,
    text = 0x1,
    binary = 0x2,
    close = 0x8,
    ping = 0x9,
    pong = 0xA
};

// Struktura ramki WebSocket
struct frame {
    bool fin = true;
    bool rsv1 = false;  // RSV1 bit - oznacza kompresję permessage-deflate
    opcode op = opcode::text;
    bool mask = false;
    uint64_t payload_len = 0;
    uint32_t masking_key = 0;
    std::vector<uint8_t> payload;
};

// Parser/generator ramek WebSocket
class frame_parser {
public:
    // Parsuje surowe dane do ramki
    static std::optional<frame> parse(const uint8_t* data, size_t len);
    
    // Serializuje ramkę do surowych danych
    static std::vector<uint8_t> serialize(const frame& f, bool mask = false, uint32_t mask_key = 0);
    
    // Tworzy ramkę tekstową
    static frame create_text_frame(const std::string& text);
    
    // Tworzy ramkę zamknięcia
    static frame create_close_frame(uint16_t code = 1000, const std::string& reason = "");
    
    // Tworzy ramkę ping
    static frame create_ping_frame();
    
    // Tworzy ramkę pong
    static frame create_pong_frame();
    
    // Oblicza rozmiar ramki w bajtach (masked=true dla ramek klient->serwer)
    static size_t frame_size(uint64_t payload_len, bool masked = false);
    
private:
    static void apply_mask(uint8_t* data, size_t len, uint32_t mask);
};

} // namespace ws
} // namespace streaming

#endif // WS_FRAME_HPP