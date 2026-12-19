// Offline checks of the glove choice, restoring and row logic. The game is faked; nothing here proves live behaviour.
#define GLOVES_TEST
#include "../src/Gloves.cpp"
#undef NDEBUG
#include <cassert>
bool equipped = false;
void nativeInit(uint64_t) {}
void nativePush64(uint64_t) {}
uint64_t* nativeCall() { static uint64_t r[2]; return r; }
BOOL nativeExists(uint64_t) { return TRUE; }
void scriptRegister(HMODULE, void (*)()) {}
void scriptUnregister(HMODULE) {}
void scriptWait(DWORD) {}
void keyboardHandlerRegister(KeyboardHandler) {}
void keyboardHandlerUnregister(KeyboardHandler) {}
unsigned keyboardBlocks=0;
unsigned padBlocks=0;
unsigned blockedKeys=0;
void blockGameInput(uint32_t what) {
    if (what==VH_BLOCK_KEYBOARD) ++keyboardBlocks;
    else { assert(what==2); ++padBlocks; }
}
void logLine(const char* s) { if (getenv("GLOVES_LOG")) puts(s); }
void showNotification(const char*) {}
int createTexture(const char*) { return 1; }
void drawImage(int, float, float, float, float, float) {}
void drawRect(float, float, float, float, uint32_t) {}
void drawText(const char*, float, float, float, uint32_t, int) {}
uint32_t getGameVersion() { return kBuild; }
void* getGameBase() { return nullptr; }

constexpr uint32_t G = 0xEABE0032u;
const Ped J{1, 7}, JCopy{2, 7}, L{3, 7};
ULONGLONG t = 1000000;
std::vector<gm::Comp> outfit(uint32_t shirt, std::initializer_list<uint32_t> gloves = {}) {
    std::vector<gm::Comp> c{{0x70d4be6a, shirt}, {0xd7c6badd, 12}};
    for (uint32_t g : gloves) c.push_back({G, g});
    return c;
}
std::vector<uint32_t> worn(Ped p) { Snap s; assert(snapshot(p, s)); return s.gloves; }
uint64_t fpOf(Ped p) { Snap s; assert(snapshot(p, s)); return s.fp; }
void pass(Character& c, Ped p, int ms) { for (int i = 0; i < ms; i += 50) restore(c, p, t += 50); }
void restart() {  // a new game process reading the same Gloves.ini
    for (auto& c : characters) { c.looks.clear(); c.ours.clear(); c.ped = {}; c.ecs = 0; c.fp = 0; }
    for (auto& c : characters) c.fitter = Fitter{};
    store::readPending();
}
using Items = std::vector<uint32_t>;
void pick(Character& c, Ped p, int choice) {
    Snap s; assert(snapshot(p, s));
    Look& k = observe(c, p, s, t);
    k.want = c.choices.want(choice);
    assert(store::save(c.key, s.fp, k.want, k.stock));
}
void preview(Character& c, Ped p, int choice, int ms = 2000) {
    for (int i = 0; i < ms; i += 50) { Snap s; assert(snapshot(p, s)); Look& k = observe(c, p, s, t += 50); fit(c, k, p, c.choices.want(choice), s, t); }
}
int main() {
    wchar_t dir[MAX_PATH]{};
    assert(GetTempPathW(MAX_PATH, dir) && GetTempFileNameW(dir, L"glv", 0, store::path));
    Character &j = characters[0], &l = characters[1];

    // Keyboard can enter the first live row without any controller packet.
    {
        using namespace wardrobe;
        shared().alive[2].store(GetTickCount64());
        pad::set(pad::Last);
        pad::keyboard(VK_DOWN,0,0,0,0,0,0);
        assert(pad::state.load()==(pad::Focus | 2<<8));
        assert(pad::event.exchange(Key::None)==Key::Down && keyboardBlocks==1);
        pad::keyboard(VK_RETURN,0,0,0,0,0,0);
        assert(pad::event.exchange(Key::None)==Key::Select && keyboardBlocks==2);
        pad::set(pad::Off);
        pad::keyboard(VK_DOWN,0,0,0,0,0,0);
        assert(pad::event.load()==Key::None && keyboardBlocks==2);
        shared().alive[2].store(0);
    }
    {
        using namespace wardrobe;
        for (auto& press : pad::seen) press.store(0);
        pad::larpInput=true;
        pad::blockKey=[](int) { ++blockedKeys; };
        shared().alive[2].store(GetTickCount64());
        pad::set(pad::Last);
        pad::suppressFallback(pad::Last);
        assert(blockedKeys==1 && padBlocks==0);
        pad::keyboard(0xcb,0,0,0,0,0,0);
        assert(pad::event.load()==Key::None && pad::state.load()==pad::Last);
        pad::keyboard(0xcc,0,0,0,0,0,0);
        assert(pad::state.load()==(pad::Focus | 2<<8));
        assert(pad::event.exchange(Key::None)==Key::Down && padBlocks==1);
        pad::keyboard(VK_DOWN,0,0,0,0,0,0);
        assert(pad::event.load()==Key::None);
        pad::keyboard(0xcc,0,0,0,0,1,0);
        assert(pad::event.load()==Key::None);
        pad::keyboard(0xc3,0,0,0,0,0,0);
        assert(pad::event.exchange(Key::None)==Key::Select);
        pad::keyboard(0xc4,0,0,0,0,0,0);
        assert(pad::event.exchange(Key::None)==Key::Back);
        pad::set(pad::Off);
        pad::larpInput=false;
        pad::blockKey=nullptr;
        shared().alive[2].store(0);
    }

    // LARP with SDL: the game no longer sees the presses the row takes.
    {
        using namespace wardrobe;
        static bool down[16];
        static bool viceHides;  // ViceHook 0.19 under us: a pad block blanks A, B and the d-pad
        static unsigned before;
        viceHides=false;
        pad::sdlOriginal=[](void*,int b) { viceHides|=padBlocks!=before; return down[b] && !(viceHides && (b<2 || b>=11)); };
        before=padBlocks;
        void* device=&down;
        auto read=[&](int b,bool is) { down[b]=is; return pad::sdlButton(device,b); };
        for (auto& press : pad::seen) press.store(0);
        pad::event.store(Key::None);
        pad::larpInput=true;
        shared().alive[2].store(GetTickCount64());
        pad::set(pad::Last);
        assert(read(11,true));               // Up on the last row stays with the game
        read(11,false);
        assert(!read(12,true));              // Down is taken and enters the row
        assert(pad::event.exchange(Key::None)==Key::Down && (pad::state.load()&255)==pad::Focus);
        pad::keyboard(0xcc,0,0,0,0,0,0);     // ViceHook's copy of the same press
        assert(pad::event.load()==Key::None);
        read(12,false);
        pad::blockKey=[](int) {};
        pad::suppressFallback(pad::Focus);  // every tick while the row is focused
        assert(padBlocks==before);
        assert(!read(0,true) && pad::event.exchange(Key::None)==Key::Select);
        read(0,false);
        assert(read(5,true));                // other buttons pass
        pad::set(pad::Off);
        assert(read(12,true));               // out of the row, the game has the pad again
        read(12,false);
        pad::larpInput=false;
        pad::blockKey=nullptr;
        pad::sdlSeen.store(0);
        shared().alive[2].store(0);
    }

    // One press must move one step, whichever of the two inputs sees it first.
    {
        using namespace wardrobe;
        shared().alive[1].store(GetTickCount64());
        shared().alive[2].store(GetTickCount64());
        pad::Filter f;
        uint64_t stamp = 100;
        auto packet = [&](unsigned buttons) {
            pad::Reading r{nullptr, 1, &f, stamp, stamp};
            ++stamp;
            return f.apply(r, buttons);
        };
        auto take = []() { return pad::event.exchange(Key::None); };
        auto settle = []() { Sleep(300); pad::event.store(Key::None); shared().alive[1].store(GetTickCount64()); shared().alive[2].store(GetTickCount64()); };
        const unsigned DOWN = 128, UP = 64, RIGHT = 512, SELECT = 4;

        Sleep(300);  // the keyboard checks above count as recent presses
        // Pad first (the usual order), then the key callback for the same press.
        pad::set(pad::Last); packet(0);
        packet(DOWN);
        assert(pad::state.load() == (pad::Focus | 1 << 8) && take() == Key::Down);
        pad::keyboard(VK_DOWN, 0, 0, 0, 0, 0, 0);
        assert(take() == Key::None && pad::state.load() == (pad::Focus | 1 << 8));
        packet(0); settle();

        // Key callback first, then the pad bit VIctory derives from it, after the tick used the event.
        pad::set(pad::Last);
        pad::keyboard(VK_DOWN, 0, 0, 0, 0, 0, 0);
        assert(pad::state.load() == (pad::Focus | 1 << 8) && take() == Key::Down);
        packet(DOWN);
        assert(take() == Key::None && pad::state.load() == (pad::Focus | 1 << 8));
        packet(0); settle();

        // Moving down then up inside the window: different buttons are never merged.
        pad::set(pad::Focus, 1);
        packet(DOWN); assert(take() == Key::Down);
        packet(0);
        pad::keyboard(VK_UP, 0, 0, 0, 0, 0, 0); assert(take() == Key::Up);
        packet(UP); assert(take() == Key::None);
        packet(0); settle();

        // Right and Select from the key first, each used once.
        pad::set(pad::Focus, 2);
        pad::keyboard(VK_RIGHT, 0, 0, 0, 0, 0, 0); assert(take() == Key::Right);
        packet(RIGHT); assert(take() == Key::None);
        packet(0); settle();
        pad::set(pad::Focus, 2);
        pad::keyboard(VK_RETURN, 0, 0, 0, 0, 0, 0); assert(take() == Key::Select);
        packet(SELECT); assert(take() == Key::None);
        packet(0); settle();

        // Controller alone: every press counts, including quick repeats of one button.
        pad::set(pad::Focus, 2);
        packet(RIGHT); assert(take() == Key::Right);
        packet(0);
        packet(RIGHT); assert(take() == Key::Right);
        packet(0);
        packet(UP); assert(take() == Key::Up);
        packet(0);
        packet(SELECT); assert(take() == Key::Select);
        packet(0); settle();
        // The pad bits stay hidden from the game while a row has focus.
        pad::set(pad::Focus, 2);
        assert(packet(DOWN | 1) == 1u);
        packet(0); settle();

        // Two key presses from the keyboard alone (no pad bits) both count.
        pad::set(pad::Focus, 2);
        pad::keyboard(VK_RIGHT, 0, 0, 0, 0, 0, 0); assert(take() == Key::Right);
        pad::keyboard(VK_RIGHT, 0, 0, 0, 0, 0, 0); assert(take() == Key::Right);
        settle();

        // A held key repeats and a released key are ignored, as before.
        pad::set(pad::Focus, 2);
        pad::keyboard(VK_RIGHT, 0, 0, 0, 0, 1, 0); assert(take() == Key::None);
        pad::keyboard(VK_RIGHT, 0, 0, 0, 0, 1, 1); assert(take() == Key::None);

        // With the GameInput filter installed the game's input is not blocked: blocking a key
        // VIctory turns into a pad bit made it look released and pressed again, a second press.
        void* const keep = pad::target;
        const unsigned before = keyboardBlocks;
        pad::target = &f;
        pad::set(pad::Focus, 2); settle();
        pad::keyboard(VK_LEFT, 0, 0, 0, 0, 0, 0);
        assert(take() == Key::Left && keyboardBlocks == before);
        pad::target = keep;
        settle(); pad::set(pad::Focus, 2);
        pad::keyboard(VK_LEFT, 0, 0, 0, 0, 0, 0);
        assert(take() == Key::Left && keyboardBlocks == before + 1);

        pad::set(pad::Off); pad::event.store(Key::None);
        shared().alive[1].store(0); shared().alive[2].store(0);
        puts("PASS: one key press moves one step, from either input, controller unchanged");
    }

    // Catalog
    assert(j.choices.list.size() + l.choices.list.size() == _countof(catalog));
    for (auto& c : characters) {
        for (int i = 0; i < c.choices.count(); ++i) {
            assert(c.choices.find(c.choices.want(i)) == i);
            const int d = c.choices.jump(i, 1), u = c.choices.jump(i, -1);
            assert(c.choices.group(d) != c.choices.group(i) && (d == 0 || c.choices.group(d - 1) != c.choices.group(d)));
            assert(u == 0 || c.choices.group(u - 1) != c.choices.group(u));
            assert(c.choices.jump(d, -1) <= i || d == 0);
        }
    }
    puts("PASS: every glove reachable once per body, style jumps");

    const uint32_t A = j.choices.want(5).item, B = j.choices.want(60).item;
    // Preview, cancel, Default, on the wardrobe copy of an outfit with its own gloves
    gm::world[2] = {outfit(100, {500}), 11};
    pass(j, JCopy, 3000);
    assert(worn(JCopy) == Items{500} && gm::equips == 0);
    const uint64_t key = fpOf(JCopy);
    preview(j, JCopy, 5); assert(worn(JCopy) == Items{A});
    preview(j, JCopy, 60); assert(worn(JCopy) == Items{B});
    preview(j, JCopy, 1); assert(worn(JCopy).empty());
    assert(fpOf(JCopy) == key);
    pass(j, JCopy, 3000); assert(worn(JCopy) == Items{500});
    puts("PASS: preview, removal and cancel restore the outfit's own gloves, outfit key unchanged");

    // Save per outfit, switch outfits, character
    preview(j, JCopy, 5); pick(j, JCopy, 5); pass(j, JCopy, 1000);
    gm::world[1] = {outfit(100, {500}), 21};
    WardrobeCommit exit{key,key,j.choices.want(5)};
    for(int i=0;i<30;++i) exit.apply(j,J,t+=50);
    assert(worn(J) == Items{A});
    gm::world[1].comps = outfit(100,{500}); // the wardrobe dresses the original actor again
    for(int i=0;i<30;++i) exit.apply(j,J,t+=50);
    assert(worn(J) == Items{A});
    gm::world[1] = {outfit(200), 22};
    exit.apply(j,J,t+=50);
    assert(worn(J).empty());
    pass(j, J, 4000); assert(worn(J).empty());
    pick(j, J, 60); pass(j, J, 2000); assert(worn(J) == Items{B});
    // clothes swapped in place with our pair still on
    gm::world[1].comps[0].item = 300;
    pass(j, J, 4000); assert(worn(J).empty());
    gm::world[1] = {outfit(100, {500}), 23};
    pass(j, J, 4000); assert(worn(J) == Items{A});
    gm::world[3] = {outfit(100, {700}), 31};
    pass(l, L, 4000); assert(worn(L) == Items{700});
    puts("PASS: outfits and characters keep separate choices");

    // Shades on the preview only: the player outside has the same clothes without them
    {
        gm::world[2] = {outfit(400), 12};
        gm::world[2].comps.push_back({0xD49A5421u, 77});
        Snap seen; assert(snapshot(JCopy, seen) && seen.rest != seen.fp);
        gm::world[1] = {outfit(400), 24};
        assert(fpOf(J) == seen.rest);
        pass(j, J, 2000); assert(worn(J).empty());  // seen before the choice, as in the live trace
        const Want chosen = j.choices.want(5);
        assert(store::save(j.key, seen.rest, chosen, {}) && store::save(j.key, seen.fp, chosen, {}));
        WardrobeCommit out{seen.fp, seen.rest, chosen};
        for (int i = 0; i < 40; ++i) out.apply(j, J, t += 50);
        assert(worn(J) == Items{A});
        WardrobeCommit off{seen.fp, seen.rest, j.choices.want(0)};  // Default takes them off again
        for (int i = 0; i < 160; ++i) off.apply(j, J, t += 50);
        assert(worn(J).empty());
        assert(store::save(j.key, seen.rest, chosen, {}));
        restart(); gm::world[1].ecs = 25;
        pass(j, J, 4000); assert(worn(J) == Items{A});
        for (uint32_t cat : {0xF8BB65BEu, 0x7505EF42u}) {  // armor, then a mask, put on in play
            gm::world[1].comps = outfit(400);
            pass(j, J, 2000);
            gm::world[1].comps = outfit(400);  // the game redresses the body without our gloves
            gm::world[1].comps.push_back({cat, 88});
            pass(j, J, 4000); assert(worn(J) == Items{A});
        }
        share(j, seen.rest, j.choices.want(60));  // a later choice reaches the looks already seen
        pass(j, J, 4000); assert(worn(J) == Items{B});
        puts("PASS: armor and mask keep the outfit's choice");
        {   // armor takes the jacket off and it stays off; the choice was saved by a build that keyed the jacket
            auto jacket = outfit(900);
            jacket.push_back({0xB82D0DBAu, 41});
            gm::world[1] = {jacket, 26};
            assert(store::save(j.key, fpOf(J), j.choices.want(5), {}));
            pass(j, J, 4000); assert(worn(J) == Items{A});
            gm::world[1].comps = outfit(900);
            gm::world[1].comps.push_back({0xF8BB65BEu, 88});
            pass(j, J, 4000); assert(worn(J) == Items{A});
            gm::world[1].comps = outfit(900);
            pass(j, J, 4000); assert(worn(J) == Items{A});
            gm::world[1] = {outfit(400), 24};
            puts("PASS: a jacket taken off by armor keeps the choice");
        }
        puts("PASS: shades on the preview only keep the choice on the player, after a restart too");
    }

    // Restart: cold asset, slow stream, then failure and recovery
    restart(); gm::loaded = false;
    gm::world[1] = {outfit(100, {500}), 41};
    pass(j, J, 5000); assert(worn(J) == Items{500} && j.fitter.busy());
    gm::loaded = true; pass(j, J, 1000); assert(worn(J) == Items{A});
    restart(); gm::streams = gm::loaded = false;
    gm::world[1] = {outfit(100, {500}), 42};
    pass(j, J, 20000); assert(worn(J) == Items{500} && store::load(j.key, key).item == A);
    gm::streams = gm::loaded = true; pass(j, J, 31000); assert(worn(J) == Items{A});
    // The save kept our pair on: Default must still find the real ones
    restart(); gm::world[1] = {outfit(100, {A}), 43};
    pass(j, J, 3000); assert(worn(J) == Items{A});
    pick(j, J, 0); pass(j, J, 3000); assert(worn(J) == Items{500});
    assert(store::load(j.key, key).kind == Kind::Inherit);
    pick(j, J, 1); pass(j, J, 2000); assert(worn(J).empty());
    restart(); gm::world[1] = {outfit(100, {500}), 44};
    pass(j, J, 4000); assert(worn(J).empty());
    pick(j, J, 0); pass(j, J, 3000); assert(worn(J) == Items{500});
    puts("PASS: restart, slow or missing assets keep the choice, Default after a restart");

    // Script native refuses: the direct removal takes over. Equip refused: backs off, keeps the choice.
    gm::nativeRemoves = false; pick(j, J, 5); pass(j, J, 3000); assert(worn(J) == Items{A}); gm::nativeRemoves = true;
    gm::accepts = false; gm::equips = 0; pick(j, J, 60); pass(j, J, 60000); assert(gm::equips >= 3 && gm::equips < 22);
    gm::accepts = true; pass(j, J, 31000); assert(worn(J) == Items{B});

    // Crash guard: one interrupted start retries, the second in a row waits a session
    pick(j, J, 5); store::pending(A); restart(); assert(!store::blocked);
    store::pending(A); restart(); assert(store::blocked == A);
    gm::world[1] = {outfit(100, {500}), 51};
    pass(j, J, 4000); assert(worn(J) == Items{500} && store::load(j.key, key).item == A);
    restart(); assert(!store::blocked); pass(j, J, 4000); assert(worn(J) == Items{A});
    restart(); assert(!store::lastItem);
    puts("PASS: refusals back off, crash guard waits one session and never drops the choice");

    // Gloves the game does not know yet: a look brings in their clothing file first, also after a restart
    {
        unsigned global = 0;  // in the base table, seen ready in game
        for (const auto& g : catalog) global += !looks::find(g.item);
        assert(global <= 12);
        const auto& src = *looks::find(B);
        gm::needs[B] = src.look[0].filed;
        pick(j, J, 60); pass(j, J, 2000); assert(worn(J) == Items{B} && gm::asked.size() == 1 && gm::asked[0] == src.look[0].filed);
        restart(); gm::files.clear(); gm::filesLoad = false;
        gm::world[1] = {outfit(100, {500}), 61};
        pass(j, J, 20000); assert(worn(J) == Items{500} && store::load(j.key, key).item == B);
        gm::filesLoad = true; pass(j, J, 60000); assert(worn(J) == Items{B});
        gm::needs.clear(); pick(j, J, 5); pass(j, J, 4000); assert(worn(J) == Items{A});
    }
    puts("PASS: gloves outside the base table are fetched on demand and after a restart, choices survive a failure");

    // The other protagonist is dressed while the player is somebody else, each with their own fitter
    {
        gm::world[1] = {outfit(100, {500}), 71};
        gm::world[3] = {outfit(100, {700}), 72};
        pick(j, J, 5); pick(l, L, 7);
        const uint32_t LA = l.choices.want(7).item;
        for (int i = 0; i < 80; ++i) { restore(j, J, t += 50); restore(l, L, t += 50); }
        assert(worn(J) == Items{A} && worn(L) == Items{LA});
        // the game rebuilds the companion mid-way (new look id, stock gloves back): it starts over and ends right
        gm::world[3] = {outfit(100, {700}), 73};
        restore(l, L, t += 50); gm::world[3].ecs = 74; gm::world[3].comps = outfit(100, {700});
        for (int i = 0; i < 80; ++i) { restore(j, J, t += 50); restore(l, L, t += 50); }
        assert(worn(J) == Items{A} && worn(L) == Items{LA});
        // a failed attempt retries within seconds, not half a minute
        gm::accepts = false; gm::world[3].ecs = 75; gm::world[3].comps = outfit(100, {700});
        for (int i = 0; i < 60; ++i) restore(l, L, t += 50);
        gm::accepts = true;
        int ms = 0; while (worn(L) != Items{LA} && ms < 8000) { restore(l, L, t += 50); ms += 50; }
        assert(worn(L) == Items{LA} && ms < 6000);
        pick(j, J, 5); pick(l, L, 0);
    }
    puts("PASS: both protagonists are dressed at once, a rebuilt ped starts over, retries are quick");

    // Hiding the hat keeps the outfit; changing anything else does not
    {
        gm::world[1] = {outfit(100, {500}), 31};
        gm::world[1].comps.push_back({0x9925C067u, 900});
        const uint64_t withHat = fpOf(J);
        gm::world[1].comps.pop_back();
        assert(fpOf(J) == withHat);
        gm::world[1].comps[0].item = 101;
        assert(fpOf(J) != withHat);
        gm::world[1] = {outfit(100, {500}), 31};
    }
    // A hat put on or off a hatless outfit uses the choice saved without it, and saving mirrors to both
    {
        gm::world[3] = {outfit(100), 41};
        pick(l, L, 7);
        const uint64_t bare = fpOf(L);
        gm::world[3].comps.push_back({0xB8F8D0AEu, 901});
        Snap s; assert(snapshot(L, s) && s.fp != bare && s.rest == bare);
        const uint32_t LA = l.choices.want(7).item;
        l.looks.clear(); l.fp = 0; l.ped = {};
        for (int i = 0; i < 80; ++i) restore(l, L, t += 50);
        assert(worn(L) == Items{LA});
        gm::world[3].comps.pop_back();
        pick(l, L, 0);
    }
    puts("PASS: a hidden hat keeps the outfit key");

    // Row controls
    {
        using namespace wardrobe;
        Snap s; assert(snapshot(J, s));
        Look& k = observe(j, J, s, t);
        selector = Selector{};
        shared().held.store(0);
        choose(j, &k, s, Key::None, t); assert(selector.mode == Mode::Focus && selector.draft == 5);
        choose(j, &k, s, Key::Left, t); assert(selector.mode == Mode::Focus);
        choose(j, &k, s, Key::Select, t); assert(selector.mode == Mode::List);
        choose(j, &k, s, Key::Right, t); assert(selector.draft == 6);
        choose(j, &k, s, Key::Back, t); assert(selector.mode == Mode::Focus && selector.draft == 5 && k.want.item == A);
        choose(j, &k, s, Key::Select, t); choose(j, &k, s, Key::Left, t); choose(j, &k, s, Key::Select, t);
        assert(selector.mode == Mode::Focus && selector.draft == 4 && store::load(j.key, s.fp) == j.choices.want(4));
        choose(j, &k, s, Key::Select, t); s.fp ^= 1; choose(j, &k, s, Key::Select, t);
        assert(selector.mode == Mode::Focus && store::load(j.key, s.fp).kind == Kind::Inherit);
        View v{}; v.watchIndex = v.cursor = 5;
        bool mine = false;
        shared().alive[1].store(GetTickCount64());
        pad::set(pad::Focus, 2); pad::event.store(Key::Up);
        assert(enter(v, mine) == Key::Up && mine);
        leave(true, false, Key::Up); assert(pad::state.load() == (pad::Focus | 1 << 8));
        assert(enter(v, mine) == Key::None && !mine);
        pad::set(pad::Focus, 2); leave(true, false, Key::Back); assert(pad::state.load() == pad::Last);
        shared().alive[1].store(0);
        pad::set(pad::Focus, 2); leave(true, false, Key::Up); assert(pad::state.load() == pad::Last);  // Gloves alone
    }
    puts("PASS: row controls, saving, changed outfit refused, hand-over to Stash Bags");
    DeleteFileW(store::path);
}
