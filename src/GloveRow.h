#pragma once
// The Gloves row under Accessories. Same controls and look as the Stash Bags row.
#define ROW_SLOT 2
#define ROW_LOG "Gloves"
#ifdef GLOVES_TRACE_OUTFIT
#include "OutfitTrace.h"
#endif
namespace wardrobe {
#include "shared/WardrobeMenu.h"
namespace preview {
template <class F> F game(Addr rva) { return reinterpret_cast<F>(Addr(getGameBase()) + rva); }
#include "shared/WardrobeActor.h"
}
#include "shared/WardrobeRows.h"
bool visible = false;

enum class Mode { Stock, Focus, List };
struct Selector {
    Mode mode = Mode::Stock;
    int draft = 0;
    uint64_t outfit = 0;  // outfit being edited
    ULONGLONG moved = 0, repeated = 0;
    bool told = false;
} selector;
std::array<WardrobeCommit,2> commits{};

// Row art is rendered by Rows.ps1 in the typeface of the Stash Bags row. Each text strip is loaded the first time it shows.
int art(const char* name) {
    static std::map<std::string, int> loaded;
    const auto it = loaded.find(name);
    if (it != loaded.end()) return it->second;
    char file[64];
    std::snprintf(file, sizeof(file), "GlovesUI/%s.png", name);
    return loaded[name] = createTexture(file);
}
void paint(const View& v, const Character& c) {
    const Place p = place(v);
    const float tx = p.x + p.width * .033f, ty = p.top + p.height * .20f, size = p.height * .39f;
    if (!p.focus || selector.mode == Mode::Stock) {
        const int label = art("row");
        if (label >= 0) drawImage(label, p.x, p.top, p.width, p.height, 1.f);
        else drawText("Gloves", tx, ty, size, 0xffffffff, 0);
        return;
    }
    const int back = art("focus");
    if (back >= 0) drawImage(back, p.x, p.top, p.width, p.height, 1.f);
    else drawRect(p.x, p.top, p.width, p.height, 0xfffffff5);
    const char kind = selector.mode == Mode::List ? 'e' : 's';
    const int i = selector.draft;
    const Glove* g = i < 2 ? nullptr : c.choices.list[size_t(i) - 2];
    char name[24];
    if (g) std::snprintf(name, sizeof(name), "%c%08X", kind, unsigned(g->item));
    else std::snprintf(name, sizeof(name), "%c%s", kind, i ? "None" : "Default");
    const int text = art(name);
    if (text >= 0) { drawImage(text, p.x, p.top, p.width, p.height, 1.f); return; }
    drawText("Gloves", tx, ty, size, 0x252533ff, 0);
    drawText(g ? g->name : i ? "No gloves" : "Default", p.x + p.width * .967f, ty, size, 0x252533ff, 2);
}
// Left or Right held down keeps going.
Key repeat(ULONGLONG now) {
    const unsigned held = shared().held.load();
    if ((held != 256 && held != 512) || now - shared().heldAt.load() < 450 || now - selector.repeated < 110) return Key::None;
    selector.repeated = now;
    return held == 256 ? Key::Left : Key::Right;
}
// Once per character, read only: how many gloves the game knows right now. The rest load when chosen.
void checkCatalog(Character& c, Ped ped) {
    if (c.checked) return;
    c.checked = true;
    unsigned ready = 0, later = 0;
    for (const Glove* g : c.choices.list) {
        uint8_t key[16];
        uint32_t gender = 0;
        if (gm::buildKey(ped, g->item, key, gender, stateOf(g->item))) ++ready;
        else if (looks::find(g->item)) ++later;
        else dbg("Gloves: %s has no source for %08X %s", c.name, g->item, g->name);
    }
    dbg("Gloves: %s catalog, %u ready, %u load on demand", c.name, ready, later);
}
void choose(Character& c, Look* look, const Snap& s, Key button, ULONGLONG now) {
    const int n = c.choices.count();
    switch (selector.mode) {
    case Mode::Stock:  // just highlighted
        selector = Selector{};
        selector.mode = Mode::Focus;
        break;
    case Mode::Focus:
        if (button == Key::Select) {
            if (!look) { showNotification("Gloves: outfit not ready. Try again."); break; }
            selector.mode = Mode::List;
            selector.draft = c.choices.find(look->want);
            selector.outfit = s.fp;
            selector.told = false;
        } else if (button == Key::Back || button == Key::Up || button == Key::Down) selector.mode = Mode::Stock;
        break;
    case Mode::List:
        if (button == Key::Back) { selector.mode = Mode::Focus; break; }
        if (!look) break;
        if (s.fp != selector.outfit) {
            selector.mode = Mode::Focus;
            showNotification("Gloves: outfit changed. Nothing saved.");
            break;
        }
        if (button == Key::None) button = repeat(now);
        if (button == Key::Select) {
            const Want w = c.choices.want(selector.draft);
            if (!look->stockKnown) { look->stock = s.gloves; look->stockKnown = true; }
            look->want = w;
            if (w.item && w.item == store::blocked) store::blocked = 0;
            if (s.rest && s.rest != s.fp) store::save(c.key, s.rest, w, look->stock);
            if (!store::save(c.key, s.fp, w, look->stock)) showNotification("Gloves: could not write Gloves.ini. This choice lasts until you quit.");
            share(c, s.rest, w);
            commits[size_t(&c-characters.data())]={s.fp,s.rest,w};
            say("Gloves: %s saved choice %d item %08X for outfit %016llX", c.name, selector.draft, w.item, (unsigned long long)s.fp);
#ifdef GLOVES_TRACE_OUTFIT
            trace::arm(s);
#endif
            selector.mode = Mode::Focus;
        } else if (button != Key::None) {
            selector.draft = button == Key::Left ? (selector.draft + n - 1) % n : button == Key::Right ? (selector.draft + 1) % n
                           : c.choices.jump(selector.draft, button == Key::Up ? -1 : 1);
            selector.moved = now;
            selector.told = false;
        }
        break;
    }
    if (selector.mode == Mode::Focus && look) selector.draft = c.choices.find(look->want);
}
bool supported() {
    uint64_t sig = 0;
    return readGame(0x2a6520, sig) && sig == 0xec83485357565641ull;
}
// `roaming`: the player is in normal play, where run() restores gloves by itself.
bool tick(int who, Ped player, bool roaming) {
    static Ped settling{};
    static int settleWho = -1;
    static ULONGLONG settleUntil = 0;
    const ULONGLONG now = GetTickCount64();
    View v{};
    if (!(pad::start() && who >= 0 && locate(v))) {
        if (visible) {
            dbg("Gloves: left Accessories");
            settleUntil = now + 4000;
        }
        if ((pad::state.load() >> 8) == ROW_SLOT) pad::set(pad::Off);
        shared().alive[ROW_SLOT].store(0);
        visible = false;
        selector = Selector{};
        // An unconfirmed preview must not stay on the wardrobe character.
        if (!roaming && now < settleUntil && settleWho == who && exists(settling)) {
            if (restore(characters[size_t(settleWho)], settling, now)) settleUntil = 0;
        } else settleUntil = 0;
        return false;
    }
    if (!visible) dbg("Gloves: matched wardrobe Accessories, %d stock rows, last row ends at %.3f", v.watchIndex + 1,
                      double((v.rows[v.watchIndex].top + v.rows[v.watchIndex].height) / v.height));
    visible = true;
    Character& c = characters[size_t(who)];
    bool mine = false;
    const int beforeRoute=pad::state.load();
    const Key button = enter(v, mine);
    if ((beforeRoute>>8)==ROW_SLOT && !mine && v.cursor!=v.watchIndex && pad::larpInput)
        say("Gloves: LARP stock focus moved from row %d to %d while Gloves was active", v.watchIndex, v.cursor);
    static const bool canPreview = supported();
    const char* lookup = "wardrobe actor routine signature did not match";
    const bool opening = mine && selector.mode == Mode::Focus && button == Key::Select;
    const Ped actor = canPreview ? preview::wardrobeActor(player, lookup, opening) : Ped{};
    static Ped last{};
    if (!(actor == last)) {
        last = actor;
        dbg("Gloves: %s", !actor.valid() ? "no available wardrobe character" : actor == player ? "using the visible player" : "using the wardrobe copy");
    }
    Snap s;
    Look* look = snapshot(actor, s) ? &observe(c, actor, s, now) : nullptr;
    if (look) { settling = actor; settleWho = who; checkCatalog(c, actor); }
    if (!mine) selector.mode = Mode::Stock;
    else {
        const Mode before = selector.mode;
        if (before == Mode::Focus && button == Key::Select && !look)
            say("Gloves: %s wardrobe outfit unavailable (%s; %s)", c.name, lookup,
                actor.valid() ? "outfit snapshot rejected" : "no actor handle");
        choose(c, look, s, before == Mode::Stock ? Key::None : button, now);
        leave(selector.mode == Mode::Stock, selector.mode == Mode::List, button);
        if (before != selector.mode) dbg("Gloves: wardrobe mode=%d action=%d", int(selector.mode), int(button));
    }
    paint(v, c);
    if (!look) return true;
    if (selector.mode == Mode::List) {
        if (now - selector.moved < 180) return true;  // settle while scrolling
        fit(c, *look, actor, c.choices.want(selector.draft), s, now);
        // Have the neighbours ready for the next press.
        if (c.fitter.done) for (int d : {1, c.choices.count() - 1}) {
            const uint32_t item = c.choices.want((selector.draft + d) % c.choices.count()).item;
            uint8_t key[16];
            uint32_t gender = 0;
            if (item && !gm::buildKey(actor, item, key, gender, stateOf(item))) looks::ask(item, now);
        }
        if (c.fitter.failed && !selector.told) { selector.told = true; showNotification("Gloves: this pair is not available right now."); }
    } else restore(c, actor, now);
    return true;
}
}  // namespace wardrobe
