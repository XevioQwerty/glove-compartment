#pragma once
// Stand-in for MetaPed.h: peds are lists of (category, item) and streaming takes as long as the test says.
namespace gm {
using Addr = uintptr_t;
Addr gameBase() { return 0; }
template <class T> bool copy(Addr a, T& r) { SIZE_T n = 0; return a >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a), &r, sizeof(r), &n) && n == sizeof(r); }
struct Comp { uint32_t cat, item; };
struct Body { std::vector<Comp> comps; unsigned ecs = 1; };
std::map<uint64_t, Body> world;
bool loaded = true, streams = true, accepts = true, nativeRemoves = true;
std::map<uint32_t, uint32_t> needs;  // item -> filed hash whose clothing file has to be loaded first
std::vector<uint32_t> asked, files;
bool filesLoad = true;
int equips = 0, requests = 0, removals = 0;
constexpr uint64_t kEquipNative = 1, kRemoveNative = 2;
bool checkSignatures(char*, size_t) { return true; }
bool readComps(Ped p, std::vector<Comp>& out, unsigned* ecs = nullptr) {
    const auto it = world.find(p.a);
    if (it == world.end()) return false;
    out = it->second.comps;
    if (ecs) *ecs = it->second.ecs;
    return true;
}
bool buildKey(Ped, uint32_t item, uint8_t (&key)[16], uint32_t& gender, uint32_t = 0) { std::memset(key, 0, 16); std::memcpy(key, &item, 4); gender = 0;
    const auto n = needs.find(item);
    return n == needs.end() || std::find(files.begin(), files.end(), n->second) != files.end(); }
bool resident(const uint8_t (&)[16]) { return loaded; }
bool request(const uint8_t (&key)[16]) {
    if ((key[8] & 15) == 4) {  // a look: brings in its clothing file
        uint32_t filed; std::memcpy(&filed, key + 4, 4); asked.push_back(filed);
        if (filesLoad) files.push_back(filed);
        return true;
    }
    ++requests; return streams;
}
bool equip(Ped p, const uint8_t (&key)[16]) {
    uint32_t item; std::memcpy(&item, key, 4); ++equips;
    if (accepts) world[p.a].comps.push_back({0xEABE0032u, item});
    return accepts;
}
bool removeDirect(Ped p, uint32_t item) {
    ++removals;
    auto& c = world[p.a].comps;
    c.erase(std::remove_if(c.begin(), c.end(), [&](const Comp& x) { return x.item == item; }), c.end());
    return true;
}
void unequip(Ped p, uint32_t item) { if (nativeRemoves) removeDirect(p, item); }
}
