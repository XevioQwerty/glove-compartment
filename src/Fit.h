#pragma once
// Puts one exact set of gloves on one ped without ever blocking a frame: make the game know the new pair, stream it,
// take the old pair off, equip, read back. The old gloves stay on until the new ones are loaded.
struct Snap {
    std::vector<gm::Comp> comps;
    unsigned ecs = 0;
    uint64_t fp = 0, rest = 0;  // rest: the key without extras (hat, shades, mask, armor, jacket), so putting one on or off keeps the outfit
    std::vector<uint32_t> gloves;  // sorted items in the `gloves` category
};
// Hiding the hat takes its piece out of the list but it is still part of the outfit: the key keeps counting it,
// as long as nothing else about the clothes changed. One entry per ped body.
struct HatMemory { unsigned ecs = 0; uint32_t cat = 0, item = 0; uint64_t rest = 0; };
HatMemory hatMemory[4];
bool isHat(uint32_t cat) { return cat == 0x9925C067u || cat == 0xB8F8D0AEu; }
// Extras go on and off outside the outfit: the wardrobe copy can wear shades the player does not, and armor or
// a mask comes on in play. Seen live: hats, shades, a mask, body armor and headgear. Other variants come from the VISE wardrobe source.
bool isExtra(uint32_t cat) {
    for (uint32_t c : {0x9925C067u, 0x1D79B81Cu, 0xF9C3EB12u, 0xB8F8D0AEu,  // hats
                       0xD49A5421u, 0xBE054C73u, 0x1C1DD8CEu,               // shades
                       0x7505EF42u, 0xAD29236Eu, 0xD06BD5B2u,               // masks
                       0xF8BB65BEu,                                          // body armor, seen live
                       0xBCC9A791u,                                          // headgear, seen live
                       0xB82D0DBAu})  // jacket: armor takes Lucia's off and leaves it off, seen live
        if (cat == c) return true;
    return false;
}
bool snapshot(Ped ped, Snap& s) {
    s = Snap{};
    if (!ped.valid() || !gm::readComps(ped, s.comps, &s.ecs)) return false;
    fp::Builder key(false), rest(false), bare(false);  // rest: no hat. bare: no extras
    uint32_t hat = 0, hatCat = 0;
    for (const auto& c : s.comps) {
        if (!key.add(c.cat, c.item)) return false;
        if (isHat(c.cat)) { hat = c.item; hatCat = c.cat; } else { rest.add(c.cat, c.item); if (!isExtra(c.cat)) bare.add(c.cat, c.item); }
        if (c.cat == fp::kGloves) s.gloves.push_back(c.item);
    }
    HatMemory* mem = nullptr;
    for (auto& m : hatMemory) if (m.ecs == s.ecs) mem = &m;
    if (!mem) { mem = &hatMemory[0]; for (auto& m : hatMemory) if (!m.ecs) { mem = &m; break; } mem->ecs = s.ecs; mem->item = 0; }
    if (hat) { mem->cat = hatCat; mem->item = hat; mem->rest = rest.id(); }
    else if (mem->item && mem->rest == rest.id()) key.add(mem->cat, mem->item);
    else mem->item = 0;
    s.rest = bare.id();
    std::sort(s.gloves.begin(), s.gloves.end());
    s.fp = key.id();
    return s.fp != 0;
}
bool has(const std::vector<uint32_t>& v, uint32_t item) { return std::find(v.begin(), v.end(), item) != v.end(); }

struct Fitter {
    enum Phase { Idle, Define, Stream, Strip, Check };
    Phase phase = Idle;
    Ped ped{};
    std::vector<uint32_t> target;
    uint32_t state = 0;  // garment state for the new pair
    uint8_t key[16]{};
    uint32_t item = 0, gender = 0, stripping = 0;
    uint64_t fpBefore = 0;
    ULONGLONG began = 0, since = 0, next = 0, retry = 0;
    unsigned ecs = 0;  // look id of the ped when the work started; a rebuilt ped starts over
    int tries = 0;
    bool done = false, failed = false, direct = false;
    bool second = false;  // use the glove's other source look
    bool known() { return gm::buildKey(ped, item, key, gender, state) || gm::buildKey(ped, item, key, gender); }
    bool busy() const { return phase != Idle; }
    void fail(const char* why, ULONGLONG now) {
        ++tries;
        retry = now + std::min<ULONGLONG>(4000, 500ull << std::min(tries, 3));
        say("Gloves: %08X %s, trying again in %u s (saved choices are kept)", item ? item : stripping, why, unsigned((retry - now) / 1000));
        phase = Idle; failed = true; stripping = 0;
    }
    // True once the ped wears exactly `want`.
    bool step(Ped who, const std::vector<uint32_t>& want, uint32_t wantState, ULONGLONG now) {
        if (who != ped || want != target) { *this = Fitter{}; ped = who; target = want; state = wantState; }
        if (now < next) return done;
        next = now + 50;
        done = false;
        Snap s;
        if (!snapshot(ped, s)) return false;
        if (ecs && s.ecs != ecs) {  // the game rebuilt this ped: nothing started before applies to it
            phase = Idle; item = stripping = 0; retry = 0; direct = false;
        }
        ecs = s.ecs;
        if (s.gloves == target) {
            if (began) {
                dbg("Gloves: wearing %08X after %u ms", target.empty() ? 0 : target[0], unsigned(now - began));
                if (s.fp != fpBefore) say("Gloves: WARNING outfit key changed %016llX -> %016llX", (unsigned long long)fpBefore, (unsigned long long)s.fp);
            }
            phase = Idle; tries = 0; failed = false; stripping = 0; began = retry = 0;
            return done = true;
        }
        if (now < retry) return false;
        uint32_t missing = 0, extra = 0;
        for (uint32_t g : target) if (!missing && !has(s.gloves, g)) missing = g;
        for (uint32_t g : s.gloves) if (!extra && !has(target, g)) extra = g;
        if (phase == Check) {
            if (missing && missing == item) {
                if (now - since >= 1200) fail("was accepted but is not worn", now);
                return false;
            }
            phase = Idle;  // next piece of a set
        }
        if (phase == Idle) {
            if (!began) { began = now; fpBefore = s.fp; }
            item = missing; since = now; stripping = 0; phase = Strip;
            if (item) phase = Define;
        }
        if (phase == Define) {
            if (!known()) {
                looks::ask(item, now, second);
                if (now - since > 6000 || !looks::find(item)) { second = !second; fail("is not known to the game for this body", now); }
                return false;
            }
            if (now != since) dbg("Gloves: %08X became known after %u ms", item, unsigned(now - since));
            phase = Strip;
            since = now;
            if (!gm::resident(key)) {
                if (!gm::request(key)) { fail("could not be requested", now); return false; }
                phase = Stream;
            }
        }
        if (phase == Stream) {
            if (!gm::resident(key)) { if (now - since > 8000) fail("did not stream in", now); return false; }
            phase = Strip;
        }
        if (extra) {
            if (stripping != extra) { stripping = extra; since = now; direct = false; gm::unequip(ped, extra); }
            else if (!direct && now - since > 400) { direct = true; gm::removeDirect(ped, extra); }
            else if (now - since > 1500) fail("could not replace the current gloves", now);
            return false;
        }
        if (!item || !gm::resident(key)) { phase = Idle; return false; }
        if (!gm::equip(ped, key)) { fail("was rejected", now); return false; }
        since = now; phase = Check;
        return false;
    }
};
