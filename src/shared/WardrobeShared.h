#pragma once
// Shared by Too Much Baggage (slot 1) and Gloves (slot 2). Both plugins map
// the same small block, so either works alone and together they agree on who
// owns the controller, which extra row is highlighted and where rows go.
// Only one of them hooks GameInput. No other file or plugin is required.
// Keep this file, WardrobePad.h, WardrobeMenu.h, WardrobeActor.h and
// WardrobeRows.h identical in both projects.
enum class Key { None, Up, Down, Left, Right, Select, Back };
struct Shared {
    std::atomic<Addr> host;             // module that installed the hooks
    std::atomic<unsigned> ready,factory;
    std::atomic<unsigned> registered;   // bit per slot, set once
    std::atomic<int> state;             // pad::Route | focused slot << 8
    std::atomic<Key> event;
    std::atomic<unsigned> held;         // D-pad bits now down
    std::atomic<ULONGLONG> heldAt,expiry;
    std::atomic<ULONGLONG> alive[4];    // last frame each slot saw Accessories
    std::atomic<unsigned> serial;
    std::atomic<Addr> recent[128];
};
Shared& shared() {
    static Shared& block=[]() -> Shared& {
        static Shared local{};
        wchar_t name[64];
        swprintf(name,64,L"Local\\WardrobeRows1_%lu",GetCurrentProcessId());
        HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),name);
        void* p=h?MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared)):nullptr;
        if(!p) logLine(ROW_LOG ": shared wardrobe state unavailable, running alone");
        return p?*static_cast<Shared*>(p):local;
    }();
    return block;
}
constexpr int lastSlot=3;
bool present(int slot) {
    auto seen=shared().alive[slot].load();
    return seen && GetTickCount64()-seen<600;
}
int nextSlot(int from) {
    for(int s=from+1;s<=lastSlot;++s) if(present(s)) return s;
    return 0;
}
int previousSlot(int from) {
    for(int s=from-1;s>0;--s) if(present(s)) return s;
    return 0;
}
