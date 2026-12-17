#pragma once
// Gloves.ini, next to the ASI. Independent of StashBag.ini.
//   [Gloves] Jason_<16 hex fingerprint>=none | 0xITEM[:0xSTATE]   absent = the outfit's own gloves
//   [Stock]  same key = the outfit's own gloves, kept so Default works after a restart
//   [Restore] Pending=0xITEM:N while gloves are being put on, N = starts in a row that ended there.
//            After two, that item waits for one session. The saved choice itself is never removed.
namespace store {
enum class Kind { Inherit, None, Item };
struct Want { Kind kind = Kind::Inherit; uint32_t item = 0, state = 0;
    bool operator==(const Want& o) const { return kind == o.kind && item == o.item && state == o.state; } };
wchar_t path[MAX_PATH]{};
uint32_t blocked = 0;                  // leave this item alone this session
uint32_t lastItem = 0, lastCount = 0;  // what the previous session ended on
uint32_t written = 0;

void readPending() {
    wchar_t v[32]{};
    blocked = lastItem = lastCount = written = 0;
    if (!path[0]) return;
    GetPrivateProfileStringW(L"Restore", L"Pending", L"", v, _countof(v), path);
    wchar_t* end = nullptr;
    lastItem = uint32_t(wcstoul(v, &end, 16));
    if (!lastItem) return;
    lastCount = end && *end == L':' ? uint32_t(wcstoul(end + 1, nullptr, 10)) : 1;
    if (lastCount >= 2) {
        blocked = lastItem;
        lastCount = 0;
        WritePrivateProfileStringW(L"Restore", L"Pending", nullptr, path);
    }
}
void init(HMODULE module) {
    const DWORD len = GetModuleFileNameW(module, path, MAX_PATH);
    wchar_t* slash = len && len < MAX_PATH ? wcsrchr(path, L'\\') : nullptr;
    constexpr wchar_t name[] = L"Gloves.ini";
    if (!slash || size_t(slash - path) + 1 + _countof(name) > MAX_PATH) { path[0] = 0; return; }
    wcscpy(slash + 1, name);
    readPending();
}
// Call before touching the game with an item, and with 0 once it is settled.
void pending(uint32_t item) {
    if (!path[0] || item == written) return;
    wchar_t v[32];
    swprintf(v, 32, L"0x%08X:%u", unsigned(item), unsigned(item == lastItem ? lastCount + 1 : 1));
    WritePrivateProfileStringW(L"Restore", L"Pending", item ? v : nullptr, path);
    if (!item && written == lastItem) lastCount = 0;
    written = item;
}
void key(const wchar_t* who, uint64_t fingerprint, wchar_t (&out)[48]) {
    swprintf(out, 48, L"%ls_%016llX", who, (unsigned long long)fingerprint);
}
Want load(const wchar_t* who, uint64_t fingerprint) {
    Want w;
    if (!path[0] || !fingerprint) return w;
    wchar_t k[48], v[32]{};
    key(who, fingerprint, k);
    GetPrivateProfileStringW(L"Gloves", k, L"", v, _countof(v), path);
    if (!wcscmp(v, L"none")) w.kind = Kind::None;
    else if (v[0] == L'0' && (v[1] == L'x' || v[1] == L'X')) {
        wchar_t* end = nullptr;
        const unsigned long item = wcstoul(v, &end, 16);
        unsigned long state = 0;
        if (end && *end == L':') { wchar_t* end2 = nullptr; state = wcstoul(end + 1, &end2, 16); end = end2; }
        if (item && end && !*end) { w.kind = Kind::Item; w.item = uint32_t(item); w.state = uint32_t(state); }
    }
    return w;
}
bool loadStock(const wchar_t* who, uint64_t fingerprint, std::vector<uint32_t>& out) {
    if (!path[0] || !fingerprint) return false;
    wchar_t k[48], v[96]{};
    key(who, fingerprint, k);
    GetPrivateProfileStringW(L"Stock", k, L"", v, _countof(v), path);
    if (!v[0]) return false;
    out.clear();
    for (const wchar_t* p = wcsstr(v, L"0x"); p; p = wcsstr(p + 2, L"0x"))
        if (const uint32_t item = uint32_t(wcstoul(p, nullptr, 16))) out.push_back(item);
    std::sort(out.begin(), out.end());
    return true;
}
bool save(const wchar_t* who, uint64_t fingerprint, const Want& w, const std::vector<uint32_t>& stock) {
    if (!path[0] || !fingerprint) return false;
    wchar_t k[48], v[96]{};
    key(who, fingerprint, k);
    if (w.kind != Kind::Inherit) {  // first, so Default is never lost
        size_t used = 0;
        for (uint32_t item : stock)
            if (used + 12 < _countof(v)) used += size_t(swprintf(v + used, _countof(v) - used, L"0x%08X ", unsigned(item)));
        if (!WritePrivateProfileStringW(L"Stock", k, used ? v : L"none", path)) return false;
    }
    if (w.kind == Kind::Item) {
        if (w.state) swprintf(v, _countof(v), L"0x%08X:0x%08X", unsigned(w.item), unsigned(w.state));
        else swprintf(v, _countof(v), L"0x%08X", unsigned(w.item));
    }
    return WritePrivateProfileStringW(L"Gloves", k, w.kind == Kind::None ? L"none" : w.kind == Kind::Item ? v : nullptr, path) != 0;
}
}  // namespace store
