#pragma once
// The game only knows the gloves in its base table and in the clothing files of peds around. A ped's clothing file is
// loaded when one of its looks is requested. Looks.inc names such a look for every glove outside the base table, and
// this asks for it the way the game does. No ped is created and no model is loaded.
// Look key (type 4), as on live peds: look id, hash it is filed under, (body << 4) | 4, 0x04, detail mask, 0xFF.
namespace looks {
struct Look { uint32_t id, filed; };
struct Source { uint32_t item; Look look[2]; };
constexpr Source sources[] = {
#include "Looks.inc"
};
const Source* find(uint32_t item) {
    for (const Source& s : sources) if (s.item == item) return &s;
    return nullptr;
}
// Asks for the clothing file that defines this glove. Repeat calls are cheap: one request per look and second.
bool ask(uint32_t item, ULONGLONG now, bool second = false) {
    const Source* s = find(item);
    if (!s) return false;
    const Look& l = s->look[second && s->look[1].id ? 1 : 0];
    static std::map<uint64_t, ULONGLONG> asked;
    ULONGLONG& last = asked[uint64_t(l.filed) << 32 | l.id];
    if (last && now - last < 1000) return true;
    last = now;
    uint8_t key[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0x04, 0x04, 0x01, 0xFF};  // lowest detail: only its definitions are wanted
    std::memcpy(key, &l.id, 4);
    std::memcpy(key + 4, &l.filed, 4);
    return gm::request(key);
}
}  // namespace looks
