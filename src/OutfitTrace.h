#pragma once
// Diagnostic only (-DGLOVES_TRACE_OUTFIT): which clothes the two outfit keys are made of.
// Records the preview character at a save, then the real player at every change for 3 minutes.
namespace trace {
ULONGLONG next = 0, armed = 0;
uint64_t lastFp = 0;
int lastVisible = -1, lastMission = -1, records = 0;

void dump(const char* who, const Snap& s) {
    say("Gloves TRACE %s: key %016llX rest %016llX look %08X, %u pieces", who,
        (unsigned long long)s.fp, (unsigned long long)s.rest, s.ecs, unsigned(s.comps.size()));
    std::string line;
    for (size_t i = 0; i < s.comps.size(); ++i) {
        char pair[32];  // '*' = counted in the outfit key
        std::snprintf(pair, sizeof(pair), " %s%08X:%08X", fp::allowed(s.comps[i].cat) && !fp::isGlove(s.comps[i].cat) ? "*" : "",
            s.comps[i].cat, s.comps[i].item);
        line += pair;
        if (line.size() > 180 || i + 1 == s.comps.size()) { say("Gloves TRACE   %s%s", who, line.c_str()); line.clear(); }
    }
}
void arm(const Snap& preview) {
    dump("preview", preview);
    armed = GetTickCount64(); next = 0;
    lastFp = 0; lastVisible = lastMission = -1; records = 0;
}
void watch(Ped player) {
    const ULONGLONG now = GetTickCount64();
    if (now < next || records >= 200 || !exists(player)) return;
    next = now + 200;
    Snap s;
    if (!snapshot(player, s)) return;
    const int visible = ENTITY::IS_ENTITY_VISIBLE(player) ? 1 : 0;
    uint8_t flag = 0xFF;
    readGame(kMissionFlagRva, flag);
    if (s.fp == lastFp && visible == lastVisible && flag == lastMission) return;
    const bool clothes = s.fp != lastFp;
    lastFp = s.fp; lastVisible = visible; lastMission = flag; ++records;
    say("Gloves TRACE player +%u ms: visible=%d mission=%d gameplay=%d key %016llX", unsigned(now - armed), visible, int(flag),
        int(gameplayVisible()), (unsigned long long)s.fp);
    if (clothes) dump("player", s);
}
}  // namespace trace
