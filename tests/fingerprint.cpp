// Offline check against the fixture hashes recorded in GLOVE-RUNTIME-FINDINGS.md item 12.
#include <cstdio>
#include <initializer_list>
#include "../src/Fingerprint.h"
static int fails = 0;
static void expect(const char* name, uint64_t got, uint64_t want) {
    std::printf("%-44s %016llX %s\n", name, (unsigned long long)got, got == want ? "ok" : "MISMATCH");
    if (got != want) ++fails;
}
int main() {
    struct P { uint32_t c, i; };
    const P base[] = {{0xB7174333, 1}, {0x1D4C528A, 2}};
    const P glove = {0xEABE0032, 0xD63D6549}, other = {0xB57E3AA1, 3};
    auto make = [&](bool tmb, bool withGlove, bool withOther) {
        fp::Builder b(tmb);
        for (auto p : base) b.add(p.c, p.i);
        if (withGlove) b.add(glove.c, glove.i);
        if (withOther) b.add(other.c, other.i);
        return b.id();
    };
    expect("tmb  base", make(true, false, false), 0xCEF48E4E7CC682F9ull);
    expect("tmb  base+glove", make(true, true, false), 0xED669719AB799B5Aull);
    expect("tmb  base+glove+(B57E3AA1,3)", make(true, true, true), 0xED669719AB799B5Aull);
    expect("gloves base", make(false, false, false), 0xCEF48E4E7CC682F9ull);
    expect("gloves base+glove", make(false, true, false), 0xCEF48E4E7CC682F9ull);
    expect("gloves base+glove+(B57E3AA1,3)", make(false, true, true), 0xCEF48E4E7CC682F9ull);
    // invariance: all three glove categories and a duffel-like category outside the allow-list
    fp::Builder h(false);
    for (auto p : base) h.add(p.c, p.i);
    h.add(fp::kAltGloves, 7); h.add(fp::kProxyGloves, 8); h.add(0x12345678, 9);
    expect("gloves 3 glove cats + unlisted cat", h.id(), 0xCEF48E4E7CC682F9ull);
    std::printf("%s\n", fails ? "FAILED" : "all fixtures match");
    return fails;
}
