#pragma once
namespace pad {
struct State { unsigned buttons; float axes[6]; };
struct Reading { void* table; uint64_t refs; void* device; uint64_t sequence, timestamp; };
using Read = bool (*)(const Reading*,State*);
Read original=nullptr;
void* target=nullptr;
bool larpInput=false;
bool isRunner(const wchar_t* executable) {
    wchar_t runner[MAX_PATH]{};
    const DWORD length=GetModuleFileNameW(nullptr,runner,MAX_PATH);
    const wchar_t* name=length && length<MAX_PATH?wcsrchr(runner,L'\\'):nullptr;
    return name && !_wcsicmp(name+1,executable);
}
using BlockKey = void (*)(int);
BlockKey blockKey=nullptr;
std::atomic<ULONGLONG> sdlSeen{0};  // last time the runner read the pad through SDL
bool sdlReading() { const ULONGLONG at=sdlSeen.load(); return at && GetTickCount64()-at<500; }
enum Route : int { Off, Last, Focus, List };
auto& state=shared().state;
auto& expiry=shared().expiry;
auto& event=shared().event;
auto& recent=shared().recent;
auto& serial=shared().serial;
#ifdef WARDROBE_TRACE
// Diagnostic only. Entries are queued from any thread and written by the host's tick.
struct Trace { ULONGLONG at; char src; int a,b,c; };
Trace ring[256];
std::atomic<unsigned> head{0};
unsigned tail=0;
void trace(char src,int a=0,int b=0,int c=0) {
    ring[head.fetch_add(1)%256]={GetTickCount64(),src,a,b,c};
}
void flushTrace() {
    unsigned end=head.load();
    if(end-tail>256) tail=end-256;
    for(;tail!=end;++tail) {
        const Trace& t=ring[tail%256];
        char line[160];
        std::snprintf(line,sizeof(line),"%s trace %llu %c %d %d %d",ROW_LOG,(unsigned long long)t.at,t.src,t.a,t.b,t.c);
        logLine(line);
    }
}
#else
inline void trace(char,int=0,int=0,int=0) {}
inline void flushTrace() {}
#endif
void set(Route r,int slot=0) {
    if(r!=Off) expiry.store(GetTickCount64()+400);
    state.store(r | slot<<8);
}
// With the GameInput filter active, one key press arrives twice: as this key
// callback and as the pad bit VIctory derives from the key. The first to
// arrive is used, and the same button from the other source within 250 ms is
// dropped. Two presses from one source are never merged.
std::atomic<ULONGLONG> seen[7];
bool fresh(Key button,int via) {
    auto& slot=seen[int(button)];
    const ULONGLONG at=GetTickCount64();
    ULONGLONG old=slot.load();
    for(;;) {
        if(old && at-(old>>1)<250 && int(old&1)!=via) return false;
        if(slot.compare_exchange_weak(old,at<<1|ULONGLONG(via))) return true;
    }
}
void suppressFallback(int route) {
    if (!larpInput || route==Off) return;
    if (blockKey) blockKey(VK_DOWN);
    if (route==Last) return;
    if (blockKey) {
        for (int vk : {VK_UP,VK_LEFT,VK_RIGHT,VK_RETURN,VK_ESCAPE,VK_BACK}) blockKey(vk);
    } else blockGameInput(VH_BLOCK_KEYBOARD);
    // VH_BLOCK_PAD_NAV also blanks ViceHook 0.19's SDL reads, beneath our filter, which would then see no presses.
    if(!sdlReading()) blockGameInput(2);
}
constexpr uint32_t controlHash(const char* text) {
    uint32_t hash=0;
    for(;*text;++text) {
        hash+=static_cast<unsigned char>(*text);
        hash+=hash<<10;
        hash^=hash>>6;
    }
    hash+=hash<<3;
    hash^=hash>>11;
    return hash+(hash<<15);
}
void suppressFrontend(int route) {
    if (!larpInput || route==Off) return;
    constexpr uint32_t down=controlHash("input_frontend_down");
    constexpr uint32_t focused[]={controlHash("input_frontend_up"),controlHash("input_frontend_left"),
        controlHash("input_frontend_right"),controlHash("input_frontend_accept"),controlHash("input_frontend_cancel")};
    for(int group : {0,2}) {
        PAD::DISABLE_CONTROL_ACTION(group,down,TRUE);
        if(route!=Last) for(uint32_t control : focused) PAD::DISABLE_CONTROL_ACTION(group,control,TRUE);
    }
}
void keyboard(DWORD key, WORD, BYTE, BOOL, BOOL alt, BOOL held, BOOL released) {
    if(key==VK_UP||key==VK_DOWN||key==VK_LEFT||key==VK_RIGHT||key==VK_RETURN||key==VK_ESCAPE||key==VK_BACK)
        trace('K',int(key),(held?1:0)|(released?2:0)|(alt?4:0)|(GetTickCount64()>expiry.load()?8:0),state.load());
    if(alt || held || released || GetTickCount64()>expiry.load()) return;
    // ViceHook exposes raw pad transitions as virtual keys, even while its game input is blocked.
    const DWORD rawKey=key;
    switch(key) {
        case 0xcbu: key=VK_UP; break;
        case 0xccu: key=VK_DOWN; break;
        case 0xcdu: key=VK_LEFT; break;
        case 0xceu: key=VK_RIGHT; break;
        case 0xc3u: key=VK_RETURN; break;
        case 0xc4u: key=VK_ESCAPE; break;
        default: break;
    }
    // GameInput owns the pad when available. Do not feed the same edge from both hooks.
    const bool padKey=key!=rawKey;
    if(padKey && (!larpInput || sdlReading())) return;
    Key button;
    switch(key) {
        case VK_UP: button=Key::Up; break;
        case VK_DOWN: button=Key::Down; break;
        case VK_LEFT: button=Key::Left; break;
        case VK_RIGHT: button=Key::Right; break;
        case VK_RETURN: button=Key::Select; break;
        case VK_ESCAPE:
        case VK_BACK: button=Key::Back; break;
        default: return;
    }
    int now=state.load();
    const int route=now&255;
    if(!(route==Focus || route==List || (route==Last && button==Key::Down))) return;
    if(!fresh(button,padKey?0:1)) { trace('d',int(button)); return; }
    if(route==Last) {
        const int first=nextSlot(0);
        if(!first || !state.compare_exchange_strong(now,Focus | first<<8)) return;
    }
    // Blocking a key VIctory turns into a pad bit makes it look released and then
    // pressed again, which is a second press. Block only when there is no filter.
    if(larpInput) suppressFallback(Focus);
    else if(!target) blockGameInput(VH_BLOCK_KEYBOARD);
    Key empty=Key::None;
    const bool stored=event.compare_exchange_strong(empty,button);
    trace('k',int(button),stored,state.load());
}

struct Filter {
    unsigned held=0, masked=0;
    uint64_t sequence=0, stamp=0;
    void* device=nullptr;
    unsigned apply(const Reading& packet,unsigned buttons) {
        if (packet.device!=device) {
            if(GetTickCount64()>expiry.load()) masked=0;
            if(!buttons) return buttons;
            if (masked) return buttons;
            *this={}; device=packet.device;
        }
        const int now=state.load(), r=now&255;
        if(GetTickCount64()>expiry.load()) masked=0;
        else if(packet.timestamp<stamp || (packet.timestamp==stamp && packet.sequence<=sequence))
            return buttons & ~((r==Focus || r==List)?0x3ccu:masked);
        stamp=packet.timestamp;
        sequence=packet.sequence;
        unsigned edge=buttons & ~held;
        if(edge&0x3cc) trace('P',int(edge&0x3cc),r,now>>8);
        if((held^buttons)&0x3c0) shared().heldAt.store(GetTickCount64());
        held=buttons;
        shared().held.store(buttons&0x3c0);
        masked &= buttons;
        if (r==Off || GetTickCount64()>expiry.load()) return buttons & ~masked;
        if (r==Last && (edge&128)) {
            const int first=nextSlot(0);
            int was=now;
            if(first && fresh(Key::Down,0) && state.compare_exchange_strong(was,Focus | first<<8)) {
                trace('p',int(Key::Down),1,int(Focus | first<<8));
                event.store(Key::Down);
                masked |= buttons & 0x3cc;
            }
        } else if (r==Focus || r==List) {
            masked |= buttons & 0x3cc;
            Key k=edge&8?Key::Back:edge&4?Key::Select:edge&64?Key::Up:
                  edge&128?Key::Down:edge&256?Key::Left:edge&512?Key::Right:Key::None;
            Key empty=Key::None;
            if(k!=Key::None && fresh(k,0)) { const bool stored=event.compare_exchange_strong(empty,k); trace('p',int(k),stored,now); }
        }
        return buttons & ~masked;
    }
};
bool read(const Reading* packet,State* out) {
    if (!original(packet,out)) return false;
    static SRWLOCK lock=SRWLOCK_INIT;
    static Filter filter;
    AcquireSRWLockExclusive(&lock);
    out->buttons=filter.apply(*packet,out->buttons);
    ReleaseSRWLockExclusive(&lock);
    return true;
}
// LARP reads its pad with SDL_GetGamepadButton, which ViceHook's XInput-only
// blocking does not reach. Feed each answer through the same filter as GameInput.
using SdlButton=bool (*)(void*,int);
SdlButton sdlOriginal=nullptr;
void* sdlTarget=nullptr;
bool sdlButton(void* gamepad,int button) {
    const bool down=sdlOriginal(gamepad,button);
#ifdef WARDROBE_TRACE
    {  // every change the runner reads, per pad handle: S button down handle
        static SRWLOCK seenLock=SRWLOCK_INIT;
        static void* handles[4]{};
        static bool last[4][32]{};
        AcquireSRWLockExclusive(&seenLock);
        int h=0;
        while(h<3 && handles[h] && handles[h]!=gamepad) ++h;
        handles[h]=gamepad;
        if(button>=0 && button<32 && last[h][button]!=down) { last[h][button]=down; trace('S',button,down,h*1000+(state.load()&255)); }
        ReleaseSRWLockExclusive(&seenLock);
    }
#endif
    // South, east, d-pad up, down, left, right.
    const unsigned bit=button==0?4u:button==1?8u:button>=11 && button<=14?64u<<(button-11):0u;
    if(!bit) return down;
    static SRWLOCK lock=SRWLOCK_INIT;
    static Filter filter;
    static unsigned held=0;
    static uint64_t sequence=0;
    static void* device=nullptr;
    AcquireSRWLockExclusive(&lock);
    if(gamepad!=device) { device=gamepad; held=0; }
    held=down?held|bit:held&~bit;
    const ULONGLONG now=GetTickCount64();
    sdlSeen.store(now);
    const unsigned passed=filter.apply(Reading{nullptr,0,gamepad,++sequence,now},held);
    ReleaseSRWLockExclusive(&lock);
    return (passed&bit)!=0;
}
// Watch shop controllers as they are constructed. Verify the full live
// Accessories path before accepting any address, including recycled ones.
using Construct=Addr (*)(Addr);
Construct construct=nullptr;
void* factory=nullptr;
Addr created(Addr self) {
    Addr result=construct(self);
    recent[serial.fetch_add(1)%128].store(self);
    return result;
}
// Any other Vodka build: find the reader by what it does rather than by build.
// It returns false when out is null or the reading's flag at +0x28 is set, and
// otherwise copies the 0x1c-byte state at +0x2c into out. The compiler may lay
// out that copy differently (the 18 Dec 2026 build does), so only the start,
// the field offsets and the shared "xor al,1; ret" exit are fixed. Accept it
// only if exactly one function in executable code has that shape and exactly
// one pointer slot in read-only or data sections (its vtable) points to it.
bool scanned=false;
bool readerShape(const unsigned char* p,const unsigned char* end) {
    constexpr unsigned char head[]={0x48,0x85,0xd2,0x0f,0x94,0xc0,0x0a,0x41,0x28,0x75};
    constexpr unsigned char load[]={0xc5,0xf8,0x10,0x41,0x2c};
    if(end-p<0x40 || std::memcmp(p,head,sizeof(head))) return false;
    const unsigned skip=p[10];
    if(skip<8 || skip>0x20 || std::memcmp(p+11,load,sizeof(load))) return false;
    const unsigned char* exit=p+11+skip;
    return exit[0]==0x34 && exit[1]==0x01 && exit[2]==0xc3;
}
void* scanReader(Addr exe,IMAGE_NT_HEADERS* nt) {
    auto first=IMAGE_FIRST_SECTION(nt);
    const unsigned count=nt->FileHeader.NumberOfSections;
    const unsigned char* fn=nullptr;
    for(unsigned i=0;i<count;++i) {
        const auto& s=first[i];
        if(!(s.Characteristics&IMAGE_SCN_MEM_EXECUTE)) continue;
        auto p=reinterpret_cast<const unsigned char*>(exe+s.VirtualAddress);
        auto end=p+s.Misc.VirtualSize;
        for(;p<end;++p) {
            if(*p!=0x48 || !readerShape(p,end)) continue;
            if(fn) return nullptr;
            fn=p;
        }
    }
    if(!fn) return nullptr;
    unsigned slots=0;
    for(unsigned i=0;i<count;++i) {
        const auto& s=first[i];
        if((s.Characteristics&IMAGE_SCN_MEM_EXECUTE) || !(s.Characteristics&IMAGE_SCN_CNT_INITIALIZED_DATA)) continue;
        auto p=reinterpret_cast<const Addr*>(exe+s.VirtualAddress);
        auto n=s.Misc.VirtualSize/sizeof(Addr);
        for(size_t k=0;k<n;++k) if(p[k]==Addr(fn)) ++slots;
    }
    if(slots!=1) return nullptr;
    scanned=true;
    return const_cast<unsigned char*>(fn);
}
void* gamepadReader(Addr exe) {
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS*>(exe+reinterpret_cast<IMAGE_DOS_HEADER*>(exe)->e_lfanew);
    struct Build { DWORD stamp,size,reader,slot; };
    constexpr Build builds[]={
        {0x6b1b6aac,0x432c000,0x61e790,0xf5d4e0},
        {0x6b1d04ed,0x434f000,0x6b2500,0xf2e570},
        {0x6b1dabc2,0x43ca000,0x6dcbb0,0xf97cd0}
    };
    constexpr unsigned char signature[]={
        0x48,0x85,0xd2,0x0f,0x94,0xc0,0x0a,0x41,0x28,0x75,0x17,0xc5,0xf8,0x10,0x41,0x2c,
        0x4c,0x8b,0x41,0x3c,0x8b,0x49,0x44,0x89,0x4a,0x18,0x4c,0x89,0x42,0x10,0xc5,0xf8,
        0x11,0x02,0x34,0x01,0xc3};
    for(auto b:builds) {
        if(nt->FileHeader.TimeDateStamp!=b.stamp || nt->OptionalHeader.SizeOfImage!=b.size) continue;
        auto fn=reinterpret_cast<void*>(exe+b.reader);
        if(*reinterpret_cast<void**>(exe+b.slot)==fn && !std::memcmp(fn,signature,sizeof(signature))) return fn;
    }
    return scanReader(exe,nt);
}
bool minHookReady=false;
void hook() {
    keyboardHandlerRegister(keyboard);
    if(MH_Initialize()!=MH_OK) {
        logLine(ROW_LOG ": hook initialization failed; keyboard navigation available");
        return;
    }
    minHookReady=true;
    const bool larp=isRunner(L"larp.exe");
    auto fn=gamepadReader(Addr(GetModuleHandleW(nullptr)));
    if(fn && MH_CreateHook(fn,reinterpret_cast<void*>(read),reinterpret_cast<void**>(&original))==MH_OK &&
        MH_EnableHook(fn)==MH_OK) {
        target=fn;
        logLine(scanned?ROW_LOG ": GameInput ready (reader found by scan)":ROW_LOG ": GameInput ready");
    } else if(larp) {
        const HMODULE vh=GetModuleHandleW(L"ViceHook.dll");
        blockKey=reinterpret_cast<BlockKey>(GetProcAddress(vh,"blockGameKey"));
        larpInput=blockKey && GetProcAddress(vh,"getPadState") && nativeExists(0xF863094301664992ull);
        logLine(larpInput?ROW_LOG ": LARP wardrobe input ready (ViceHook keyboard and pad)":
            ROW_LOG ": LARP wardrobe input needs a newer ViceHook; keyboard fallback only");
        const HMODULE sdl=GetModuleHandleW(L"SDL3.dll");
        void* button=sdl?reinterpret_cast<void*>(GetProcAddress(sdl,"SDL_GetGamepadButton")):nullptr;
        if(larpInput && button && MH_CreateHook(button,reinterpret_cast<void*>(sdlButton),reinterpret_cast<void**>(&sdlOriginal))==MH_OK &&
            MH_EnableHook(button)==MH_OK) {
            sdlTarget=button;
            logLine(ROW_LOG ": LARP SDL pad filter ready");
        } else logLine(ROW_LOG ": LARP SDL pad filter unavailable; the game may also see pad presses");
    } else logLine(ROW_LOG ": GameInput unavailable; keyboard navigation available");

    constexpr unsigned char ctor[]={0x56,0x57,0x48,0x83,0xec,0x28,0x48,0x89,0xce,0xe8,0x42,0xe0,0xd5,0xff,0x48,0x8d};
    unsigned char bytes[sizeof(ctor)]{};
    auto address=reinterpret_cast<void*>(Addr(getGameBase())+0x1a3f430);
    if(readGame(0x1a3f430,bytes) && !std::memcmp(bytes,ctor,sizeof(bytes)) &&
        MH_CreateHook(address,reinterpret_cast<void*>(created),reinterpret_cast<void**>(&construct))==MH_OK &&
        MH_EnableHook(address)==MH_OK) {
        factory=address;
        shared().factory.store(1);
        logLine(ROW_LOG ": menu controller tracking ready");
    }
}
// The first plugin to get here hooks for both. If it is ever unloaded, the
// other one takes over on its next call.
bool start() {
    auto& s=shared();
    s.registered.fetch_or(1u<<ROW_SLOT);
    if(s.ready.load()) return true;
    Addr none=0;
    if(!s.host.compare_exchange_strong(none,Addr(&original))) return false;
    hook();
    s.ready.store(1);
    return true;
}
void stop() {
    shared().alive[ROW_SLOT].store(0);
    if(shared().host.load()==Addr(&original)) {
        keyboardHandlerUnregister(keyboard);
        set(Off);
        shared().ready.store(0);
        shared().factory.store(0);
        if(factory) MH_DisableHook(factory);
        if(target) MH_DisableHook(target);
        if(sdlTarget) MH_DisableHook(sdlTarget);
        sdlTarget=nullptr;
        if(minHookReady) MH_Uninitialize();
        minHookReady=false;
        larpInput=false;
        event.store(Key::None);
        shared().held.store(0);
        target=factory=nullptr;
        shared().host.store(0);
    }
}
}
