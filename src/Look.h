#pragma once
// What each character should wear on their hands, per outfit, and keeping it that way.
constexpr uint32_t kBaseState = 0x44E21C90u;  // joaat("base"), the garment state of the Catalog.inc gloves
struct Glove { uint32_t item; bool female, story; uint8_t style; const char* name; };
constexpr Glove catalog[] = {
    {0xD63D6549u, false, false, 0, "Mayhem Racing Gloves"},  // sold in the game's own catalog, default state
    {0x51A1206Fu, true, false, 0, "Mayhem Racing Gloves"},
#include "Catalog.inc"
};
int section(const Glove& g) { return g.story ? 0 : 1 + g.style; }
uint32_t stateOf(uint32_t item) { return item == catalog[0].item || item == catalog[1].item ? 0 : kBaseState; }

// Choices for one body: 0 Default, 1 No gloves, then story gloves, then style by style.
struct Choices {
    std::vector<const Glove*> list;
    explicit Choices(bool female) {
        for (const Glove& g : catalog) if (g.female == female) list.push_back(&g);
        std::stable_sort(list.begin(), list.end(), [](const Glove* a, const Glove* b) { return section(*a) < section(*b); });
    }
    int count() const { return 2 + int(list.size()); }
    int group(int i) const { return i < 2 ? -1 : section(*list[size_t(i) - 2]); }
    Want want(int i) const {
        Want w;
        if (i == 1) w.kind = Kind::None;
        if (i >= 2) { w.kind = Kind::Item; w.item = list[size_t(i) - 2]->item; w.state = stateOf(w.item); }
        return w;
    }
    int find(const Want& w) const {
        if (w.kind != Kind::Item) return w.kind == Kind::None ? 1 : 0;
        for (size_t i = 0; i < list.size(); ++i) if (list[i]->item == w.item) return int(i) + 2;
        return 0;
    }
    // First entry of the previous or next style.
    int jump(int i, int dir) const {
        const int n = count();
        const int g = group(i);
        if (dir > 0) {
            while (i < n && group(i) == g) ++i;
            return i % n;
        }
        while (i > 0 && group(i - 1) == g) --i;
        i = (i + n - 1) % n;
        while (i > 0 && group(i - 1) == group(i)) --i;
        return i;
    }
};

struct Look {
    Want want;                    // saved choice
    std::vector<uint32_t> stock;  // the outfit's own gloves
    bool stockKnown = false;
    bool touched = false;         // something other than the stock gloves may be on
    uint64_t rest = 0;            // the key without extras
};
struct Character {
    Hash hash;
    const char* name;
    const wchar_t* key;
    Choices choices;
    std::map<uint64_t, Look> looks{};
    std::vector<uint32_t> ours{};  // everything this plugin puts on this character
    Ped ped{};
    unsigned ecs = 0;
    uint64_t fp = 0;
    ULONGLONG seen = 0, nextLook = 0;
    bool checked = false;
    Fitter fitter{};  // one per character: the companion may be dressed while the player is
    Character(Hash h, const char* n, const wchar_t* k, bool female) : hash(h), name(n), key(k), choices(female) {}
};
std::array<Character, 2> characters{{
    {0x072B3FF4, "Jason", L"Jason", false},
    {0xD058819F, "Lucia", L"Lucia", true},
}};

// Learn the outfit on this ped: its saved choice and its own gloves.
Look& observe(Character& c, Ped ped, const Snap& s, ULONGLONG now) {
    const bool sameBody = c.ped == ped && c.ecs == s.ecs;
    const bool fresh = !sameBody || c.fp != s.fp;
    const bool first = !c.looks.count(s.fp);
    Look& look = c.looks[s.fp];
    if (first) {
        look.want = store::load(c.key, s.fp);
        // An extra put on or off is the same outfit: use what was saved without them.
        if (look.want.kind == Kind::Inherit && s.rest && s.rest != s.fp) look.want = store::load(c.key, s.rest);
        look.stockKnown = store::loadStock(c.key, s.fp, look.stock);
        // A choice saved before this item counted as an extra: keep it for when the extra comes off.
        if (look.want.kind != Kind::Inherit && s.rest && s.rest != s.fp && store::load(c.key, s.rest).kind == Kind::Inherit)
            store::save(c.key, s.rest, look.want, look.stock);
        if (look.want.kind == Kind::Item && !has(c.ours, look.want.item)) c.ours.push_back(look.want.item);
    }
    look.rest = s.rest;
    bool mine = false;
    for (uint32_t g : s.gloves) mine |= has(c.ours, g);
    if (mine && !look.stockKnown && sameBody && fresh) look.stockKnown = true;  // the clothes changed around our pair: bare hands
    if (mine && look.stockKnown && s.gloves != look.stock) look.touched = true;
    if (!mine && !c.fitter.busy() && !look.touched) {
        // Bare hands right after a saved "No gloves" say nothing about the outfit.
        if (!s.gloves.empty()) { look.stock = s.gloves; look.stockKnown = true; }
        else if (!look.stockKnown && look.want.kind != Kind::None && now - c.seen > 1500 && !fresh) { look.stock.clear(); look.stockKnown = true; }
    }
    if (fresh) {
        c.ped = ped; c.ecs = s.ecs; c.fp = s.fp; c.seen = now;
        dbg("Gloves: %s outfit %016llX wears %08X, saved %s %08X", c.name, (unsigned long long)s.fp, s.gloves.empty() ? 0 : s.gloves[0],
            look.want.kind == Kind::Inherit ? "Default" : look.want.kind == Kind::None ? "No gloves" : "item", look.want.item);
    }
    return look;
}
// Work toward a choice. Default does nothing unless this plugin changed the gloves before.
bool fit(Character& c, Look& look, Ped ped, const Want& w, const Snap& s, ULONGLONG now) {
    if (w.kind == Kind::Inherit && !look.touched) return true;
    if (!look.stockKnown) { look.stock = s.gloves; look.stockKnown = true; }
    std::vector<uint32_t> target;
    uint32_t state = 0;
    if (w.kind == Kind::Inherit) target = look.stock;
    if (w.kind == Kind::Item) {
        target.push_back(w.item);
        state = w.state;
        if (!has(c.ours, w.item)) c.ours.push_back(w.item);
    }
    const bool change = target != s.gloves;
    if (change) look.touched = true;
    Fitter& fitter = c.fitter;
    const bool waiting = fitter.ped == ped && fitter.target == target && now < fitter.retry;
    if (change && !waiting) store::pending(target.empty() ? 0 : target[0]);
    const bool done = fitter.step(ped, target, state, now);
    if (done || fitter.failed) store::pending(0);
    if (done && w.kind == Kind::Inherit) look.touched = false;
    return done;
}
// Put the saved choice on. Waits a moment after an outfit appears: the game may still be dressing the
// ped, and Too Much Baggage reads the untouched outfit once to find choices saved by older versions.
bool restore(Character& c, Ped ped, ULONGLONG now) {
    Snap s;
    if (!snapshot(ped, s)) return false;
    Look& look = observe(c, ped, s, now);
    if (now - c.seen < 1600 && !look.touched) return false;
    Want w = look.want;
    if (w.kind == Kind::Item && w.item == store::blocked) w = Want{};
    return fit(c, look, ped, w, s, now);
}

void share(Character& c, uint64_t rest, const Want& w) {
    for (auto& [key, look] : c.looks)
        if (rest && look.rest == rest && store::load(c.key, key).kind == Kind::Inherit) look.want = w;
}

struct WardrobeCommit {
    uint64_t outfit=0, withoutHat=0;
    Want want{};
    ULONGLONG deadline=0;
    bool reported=false, applied=false;

    bool apply(Character& c, Ped player, ULONGLONG now) {
        if (!outfit) return false;
        if (!deadline) deadline=now+6000;
        if (now>=deadline) {
            if (!applied) say("Gloves: %s wardrobe exit restore timed out for %016llX", c.name, (unsigned long long)outfit);
            *this={};
            return false;
        }
        Snap live;
        if (!snapshot(player,live)) return false;
        const bool matches=live.fp==outfit || (withoutHat && live.rest==withoutHat);
        if (!reported) {
            say("Gloves: %s wardrobe exit outfit %016llX, selected %016llX (%s)", c.name,
                (unsigned long long)live.fp, (unsigned long long)outfit, matches?"matched":"waiting for match");
            reported=true;
        }
        if (!matches || now<deadline-5750 || (want.kind==Kind::Item && want.item==store::blocked)) return false;
        Look& look=observe(c,player,live,now);
        // The player can match without the preview's hat or shades: the confirmed choice goes there too, Default included.
        look.want=want;
        if (!fit(c,look,player,want,live,now)) return false;
        if (!applied) say("Gloves: %s wardrobe exit choice applied on player (%08X)", c.name,want.item);
        applied=true;
        return true;
    }
};
