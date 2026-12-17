#pragma once
// Game access for build 1794606036 only. Every routine is called only after its
// leading bytes match the signatures below (taken from Kerosene's metaped.cpp,
// which tested them live, and from Too Much Baggage's own guards).
// Reads use ReadProcessMemory, as in Too Much Baggage, so a bad pointer fails
// the read instead of faulting. Game routines themselves are NOT wrapped in SEH.
namespace gm {
using Addr = uintptr_t;
Addr gameBase() { return reinterpret_cast<Addr>(getGameBase()); }
template <class T> bool copy(Addr a, T& r) {
    SIZE_T n = 0;
    return a >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a), &r, sizeof(r), &n) && n == sizeof(r);
}
template <class T> T value(Addr a) { T r{}; return copy(a, r) ? r : T{}; }
template <class F> F fn(Addr rva) { return reinterpret_cast<F>(gameBase() + rva); }

struct Sig { Addr rva; const char* name; std::array<uint8_t, 28> bytes; size_t n; };
constexpr Addr kResolve = 0x350170, kMeta = 0xFE83B0, kLockIn = 0x4B40, kLockOut = 0x4D9DAB0, kLock = 0xAAD44E0;
constexpr Addr kKey = 0x1A67930, kResident = 0x19E4DD0, kRequest = 0x7A0E80, kRemoveItem = 0x19E50C0;
const Sig sigs[] = {
    {kResolve, "resolve ped", {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x56, 0x71}, 8},
    {kMeta, "metaped lookup", {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00}, 12},
    {kLockIn, "lock enter", {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53}, 8},
    {kLockOut, "lock leave", {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A}, 8},
    {kKey, "item key", {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x44, 0x89, 0xC0, 0x44, 0x89, 0xC5,
                        0x89, 0x11, 0x44, 0x89, 0x49, 0x04, 0x66, 0xC7, 0x41, 0x09}, 24},
    {kResident, "asset resident", {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0x48, 0x8D, 0x7C, 0x24, 0x20,
                                   0x48, 0x89, 0xF9, 0x48, 0x89, 0xF2, 0xE8}, 21},
    {kRequest, "asset request", {0x56, 0x57, 0x48, 0x83, 0xEC, 0x78, 0x4C, 0x89, 0xC8, 0x4C, 0x8B, 0x8C, 0x24, 0xB8, 0x00,
                                 0x00, 0x00, 0x48, 0x89, 0xCF, 0x48, 0x8B, 0x8C, 0x24, 0xB0, 0x00, 0x00, 0x00}, 28},
    {kRemoveItem, "remove item", {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x44, 0x89, 0xC3, 0x89, 0xD6, 0x89, 0xCD, 0xE8}, 16},
};
// Fills `observed` with the first bytes of the first routine that does not match.
bool checkSignatures(char* why, size_t cap) {
    for (const Sig& s : sigs) {
        uint8_t got[28]{};
        SIZE_T n = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(gameBase() + s.rva), got, s.n, &n) || n != s.n ||
            std::memcmp(got, s.bytes.data(), s.n)) {
            std::snprintf(why, cap, "%s routine (RVA %X) is not where build 1794606036 has it", s.name, unsigned(s.rva));
            return false;
        }
    }
    return true;
}

constexpr uint64_t kEquipNative = 0x33E80177B03DA5B6ull, kRemoveNative = 0xD91AA37E72B91618ull;

struct Comp { uint32_t cat, item; };

// The game's engine lock, as in Too Much Baggage's preview::Guard. Never hold it across
// WAIT, streaming, or a native that takes the lock itself (equip does).
struct Guard {
    Addr lock = gameBase() + kLock;
    Guard() { fn<void (*)(Addr)>(kLockIn)(lock); }
    ~Guard() { fn<void (*)(Addr)>(kLockOut)(lock); }
};

// CPed* for a script reference (0 when gone).
Addr resolve(Ped ped) {
    alignas(16) Ped copyOf = ped;
    return fn<Addr (*)(Ped*)>(kResolve)(&copyOf);
}

// All MetaPed components of a ped as (category, item). `ecs` is the ped's look id; it changes
// when the game rebuilds the ped, so it doubles as a rebuild marker.
bool readComps(Ped ped, std::vector<Comp>& out, unsigned* ecsOut = nullptr) {
    out.clear();
    Guard lock;
    const Addr cped = resolve(ped);
    unsigned ecs = 0;
    if (!cped || !copy(cped + 0x9C, ecs) || !ecs) return false;
    const Addr m = fn<Addr (*)(unsigned)>(kMeta)(ecs);
    unsigned n = 0;
    if (!m || !copy(m + 0x160, n) || n > 512) return false;  // zero rows is a real, empty look
    for (unsigned j = 0; j < n; ++j) {
        const Addr block = value<Addr>(m + 0x168 + (j / 3) * 8);
        const Addr item = block ? value<Addr>(block + (j % 3) * 0x28) : 0;
        uint32_t f[2];
        if (!item || !copy(item + 0x50, f)) { out.clear(); return false; }
        out.push_back({f[1], f[0]});
    }
    if (ecsOut) *ecsOut = ecs;
    return true;
}

// Item key for this ped's body, built exactly as Kerosene does (0x02F800E0's own steps).
// gender: model-info +0x264 is neither 0 nor 0xF6A70676 -> 1, else 0.
bool buildKey(Ped ped, uint32_t item, uint8_t (&key)[16], uint32_t& gender, uint32_t state = 0) {
    std::memset(key, 0, sizeof(key));
    uint32_t h = 0;
    {
        Guard lock;  // released before the game's key builder runs
        const Addr cped = resolve(ped);
        const Addr mi = cped ? value<Addr>(cped + 0x20) : 0;
        if (!mi || !copy(mi + 0x264, h)) return false;
    }
    gender = (h != 0 && h != 0xF6A70676u) ? 1u : 0u;
    using KeyFn = uint8_t* (__fastcall*)(uint8_t*, uint32_t, uint32_t, uint32_t);
    fn<KeyFn>(kKey)(key, item, gender, state);
    key[10] = 0x0F;
    uint32_t got;
    std::memcpy(&got, key, 4);
    return got == item;  // an item with no version for this body comes back zeroed
}
bool resident(const uint8_t (&key)[16]) {
    using Fn = uint8_t (__fastcall*)(const uint8_t*);
    return fn<Fn>(kResident)(key) != 0;
}
struct Delegate { const void* ctx; uint64_t invoke, copy, destroy; };
static_assert(sizeof(Delegate) == 32, "the game copies a delegate as 32 bytes");
bool request(const uint8_t (&key)[16]) {
    using Fn = void* (__fastcall*)(uint8_t*, const uint8_t*, uint32_t, const float*, const Delegate*, const Delegate*);
    alignas(16) uint8_t out[16] = {};
    alignas(16) float pos[4] = {};
    alignas(16) Delegate none[2] = {};
    fn<Fn>(kRequest)(out, key, 0, pos, &none[0], &none[1]);
    return std::memcmp(out, key, 12) == 0;
}
bool equip(Ped ped, const uint8_t (&key)[16]) {
    uint64_t lo; uint32_t hi;
    std::memcpy(&lo, key, 8);
    std::memcpy(&hi, key + 8, 4);
    return vh::invoke<BOOL>(kEquipNative, ped, lo, hi, TRUE) != FALSE;
}
void unequip(Ped ped, uint32_t item) { vh::invoke<void>(kRemoveNative, ped, item); }
// The game's own RemoveMetaPedItem(ecs, item, hideProxy=0): finds the piece by definition +0x50 whatever pack it came
// from. The script native above only knows items of the item database for the ped's type (Kerosene notes).
bool removeDirect(Ped ped, uint32_t item) {
    unsigned ecs = 0;
    {
        Guard lock;
        const Addr cped = resolve(ped);
        if (!cped || !copy(cped + 0x9C, ecs) || !ecs) return false;
    }
    fn<void (__fastcall*)(unsigned, uint32_t, uint32_t)>(kRemoveItem)(ecs, item, 0);
    return true;
}
}  // namespace gm
