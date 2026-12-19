// Gloves: a Gloves row under Accessories in the wardrobe, with a choice per outfit for Jason and Lucia.
// Build 1794606036 only. Works alone or next to Too Much Baggage 1.8 (see shared/WardrobeShared.h).
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>
#include "MinHook.h"
#include "main.h"
#include "natives.h"
#include "Fingerprint.h"

namespace {
constexpr uint32_t kBuild = 1794606036;
constexpr uintptr_t kMissionFlagRva = 0x98F84A8;  // same gate as Too Much Baggage
HMODULE moduleHandle;

[[maybe_unused]] void say(const char* text) { logLine(text); }
template <class... A> void say(const char* fmt, A... a) {
    char line[256];
    std::snprintf(line, sizeof(line), fmt, a...);
    logLine(line);
}
// Routine progress goes through dbg(), which prints only in a build made with -DGLOVES_VERBOSE.
// Problems, saved choices and start-up always go through say().
#ifdef GLOVES_VERBOSE
#define dbg say
#else
template <class... A> void dbg(const char*, A...) {}
#endif
#ifdef GLOVES_TEST
#include "../tests/FakeMetaPed.h"
#else
#include "MetaPed.h"
#endif
#include "Store.h"
#include "Looks.h"
#include "Fit.h"
using store::Kind;
using store::Want;
#include "Look.h"

template <typename T> bool readGame(uintptr_t rva, T& out) { return gm::gameBase() && gm::copy(gm::gameBase() + rva, out); }
bool exists(Entity e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e); }
int playerCharacter(Ped player) {
    for (size_t i = 0; i < characters.size(); ++i) {
        const Entity record = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(characters[i].hash);
        if (record.valid() && PERSCHAR::_GET_PERSCHAR_PED_INDEX(record) == player) return int(i);
    }
    return -1;
}
// The other protagonist when they are standing in the world (a meet-up, or after a switch). 0 when not.
Ped companion(int active, Ped player) {
    if (active < 0) return {};
    const Entity record = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(characters[size_t(1 - active)].hash);
    if (!record.valid()) return {};
    const Ped ped = PERSCHAR::_GET_PERSCHAR_PED_INDEX(record);
    return exists(ped) && !(ped == player) ? ped : Ped{};
}
bool gameplayVisible() {
    return !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && CAM::IS_SCREEN_FADED_IN() && CAM::IS_GAMEPLAY_CAM_RENDERING();
}
bool freeRoam() {
    uint8_t mission = 1;
    return readGame(kMissionFlagRva, mission) && mission == 0 && gameplayVisible();
}
#include "GloveRow.h"

void run() {
    if (getGameVersion() != kBuild) { logLine("Gloves: unsupported game build."); return; }
    constexpr uint64_t natives[] = {gm::kEquipNative, gm::kRemoveNative, 0xD1F0E9882BD42914ull, 0xCFF4391AEED220A9ull,
        0x9351E011CE38F58Eull, 0x6471F11FF69D8A77ull, 0xAD6886E212DF34E0ull, 0x0430B50DC8065BD9ull, 0xB7CB1BED799F158Eull};
    for (uint64_t n : natives) if (!nativeExists(n)) { say("Gloves: native %016llX unavailable.", (unsigned long long)n); return; }
    char why[160];
    if (!gm::checkSignatures(why, sizeof(why))) { say("Gloves: %s. Disabled.", why); return; }
    store::init(moduleHandle);
    if (store::blocked) say("Gloves: the game stopped twice while putting on %08X. Left off this session, the choice is kept.", store::blocked);
    WAIT(2000);  // let Too Much Baggage register first
    if (GetModuleHandleW(L"StashBag.asi") && !(wardrobe::shared().registered.load() & 2)) {
        logLine("Gloves: Too Much Baggage is missing its 1.8 row support. The rows would conflict, so Gloves stays off.");
        showNotification("Gloves: update Too Much Baggage to 1.8 to use both.");
        for (;;) WAIT(60000);
    }
    wardrobe::pad::start();
    logLine("Gloves 1.2.4: ready. Wardrobe, Accessories, below the last row.");
    while (true) {
        const Ped player = PLAYER::PLAYER_PED_ID();
        const int active = exists(player) ? playerCharacter(player) : -1;
        const bool roaming = active >= 0 && freeRoam();
#ifdef GLOVES_TRACE_OUTFIT
        trace::watch(player);
#endif
        if (wardrobe::tick(active, player, roaming)) { WAIT(0); continue; }
        const ULONGLONG now = GetTickCount64();
        bool busy = false;
        bool settlingPlayer = false;
        if (active >= 0 && gameplayVisible()) {
            auto& commit=wardrobe::commits[size_t(active)];
            if (commit.outfit) {
                commit.apply(characters[size_t(active)],player,now);
                settlingPlayer = commit.outfit != 0;
            }
        }
        if (roaming) {
            if (!settlingPlayer) restore(characters[size_t(active)], player, now);
            busy = characters[size_t(active)].fitter.busy();
            // The other protagonist keeps their gloves too, checked a few times a second at most.
            Character& other = characters[size_t(1 - active)];
            if (now >= other.nextLook) {
                const Ped ped = companion(active, player);
                if (ped.valid()) restore(other, ped, now);
                other.nextLook = now + (other.fitter.busy() ? 100 : 400);
            }
            busy |= other.fitter.busy();
        }
        WAIT(busy || settlingPlayer ? 50 : roaming ? 100 : 40);
    }
}
}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        moduleHandle = module;
        DisableThreadLibraryCalls(module);
        scriptRegister(module, run);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (!reserved) wardrobe::pad::stop();
        scriptUnregister(module);
    }
    return TRUE;
}
