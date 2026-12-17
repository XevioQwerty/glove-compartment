#pragma once
// Outfit fingerprint for Gloves. Pure C++ (no game or Windows calls) so it can be unit tested offline.
//
// Same category allow-list and the same FNV-1a 64 as released Too Much Baggage v1.7
// (src/Outfit.h + src/Clothing.inc, copied verbatim into Clothing.inc here), EXCEPT that
// the three glove categories are skipped. Consequences:
//  - Gloves persistence is independent of glove edits (verified by tests/fingerprint.cpp).
//  - With zero glove rows, glovesId() == tmbId(): both mods compute the same value.
//  - tmbId() reproduces what TMB v1.7 itself will compute, for diagnostics only.
#include <cstdint>

namespace fp {
constexpr uint32_t kGloves = 0xEABE0032u, kAltGloves = 0xBF41715Du, kProxyGloves = 0x8947A41Cu;
inline bool isGlove(uint32_t c) { return c == kGloves || c == kAltGloves || c == kProxyGloves; }
inline bool allowed(uint32_t cat) {
    static constexpr uint32_t list[] = {
#include "Clothing.inc"
        0x1c7cd7f5, 0x0f93a781, 0x4e347dc1};
    for (uint32_t known : list) if (known == cat) return true;
    return false;
}
struct Builder {
    bool withGloves;
    uint64_t parts[96]{};
    unsigned n = 0;
    explicit Builder(bool includeGloves) : withGloves(includeGloves) {}
    // false = unusable snapshot (zero item in a counted category, or overflow), as in TMB.
    bool add(uint32_t cat, uint32_t item) {
        if (!allowed(cat)) return true;
        if (!withGloves && isGlove(cat)) return true;
        if (!item || n >= 96) return false;
        const uint64_t key = (uint64_t(cat) << 32) | item;
        unsigned j = n++;
        while (j && parts[j - 1] > key) { parts[j] = parts[j - 1]; --j; }
        parts[j] = key;
        return true;
    }
    uint64_t id() const {
        uint64_t hash = 14695981039346656037ull;
        for (unsigned i = 0; i < n; ++i)
            for (int j = 0; j < 64; j += 8) hash = (hash ^ uint8_t(parts[i] >> j)) * 1099511628211ull;
        return n ? hash : 0;
    }
};
}  // namespace fp
