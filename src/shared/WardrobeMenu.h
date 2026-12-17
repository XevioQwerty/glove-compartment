#pragma once
// Build 1794606036. Read the live shop focus path and row labels. No UI
// objects are retained across frames without rechecking their identity.
// Included inside namespace wardrobe by both plugins.
using Addr = uintptr_t;
template<class T> bool copy(Addr address, T& result) {
    SIZE_T n = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(address), &result, sizeof(result), &n) && n == sizeof(result);
}
template<class T> T value(Addr address) {
    T result{};
    return copy(address, result) ? result : T{};
}
Addr child(Addr parent, unsigned index) {
    if (!parent || index >= value<unsigned>(parent + 0x16c)) return 0;
    const Addr list = value<Addr>(parent + 0x170);
    return list ? value<Addr>(list + index * 8) : 0;
}
#include "WardrobeShared.h"
#include "WardrobePad.h"
struct Box { float width, height, left, top; };
// watches is the last stock row (normally Watches), jewelry the row above it.
// Extra rows are placed below the last one.
constexpr unsigned maxRows=12;
struct View { Box rows[maxRows]; int cursor, watchIndex, jewelryIndex; float width, height; Addr watches,jewelry; unsigned lastLabel; };
constexpr unsigned path[] = {0x4ce02008,0xd32fea40,0x879feda4,0x8a596bb3,
    0x1468e4ae,0x6f7ec94b,0x5d891b62,0x3f15ae6d,0x9c5c7f1f,0x80d03186,0xe61816ca};
constexpr unsigned labels[] = {0x8d10f235,0x50f178c2,0xa43a55a5,0xd3aad586,0xdbe270f9};
constexpr Addr controllerVT = 0x61b9f10;
bool inspect(Addr base, Addr c, View& v) {
    unsigned focus[12]{};
    if (!c || value<Addr>(c) != base + controllerVT || value<unsigned>(c+0x80)!=12 ||
        !copy(c+0x88,focus) || std::memcmp(focus,path,sizeof(path)) ||
        value<unsigned>(c+0x1a8)<4 || value<unsigned>(c+0x1a8)>maxRows) return false;
    v.cursor = value<int>(c+0x1a0);
    const unsigned total=value<unsigned>(c+0x1a8);
    if (v.cursor<0 || unsigned(v.cursor)>=total) return false;
    const Addr context = value<Addr>(c+0x48);
    Addr node = value<Addr>(context+0x10);
    if (!node || value<unsigned>(node+0x134)!=path[2]) return false;
    v.width = value<float>(node+0x118);
    v.height = value<float>(node+0x11c);
    if (!(v.width>=640 && v.width<=16384 && v.height>=360 && v.height<=8640)) return false;
    constexpr unsigned branches[] = {3,0,0,1,0,0,0,0};
    for (unsigned i=0;i<_countof(branches);++i) {
        node=child(node,branches[i]);
        if (!node || value<unsigned>(node+0x134)!=path[i+3]) return false;
    }
    if (value<Addr>(node)!=base+0x631b060 || value<unsigned>(node+0x16c)!=total) return false;
    // Saves differ in their stock categories. Accept any extra rows, anywhere,
    // and recognize Accessories by four of its five known labels in order.
    unsigned expected=0, matched=0;
    for (unsigned i=0;i<total;++i) {
        Addr r=child(node,i), t=child(r,3);
        if (!r || !t || value<Addr>(r+0x70)!=node || value<Addr>(t)!=base+0x61a2c90 ||
            (int(i)==v.cursor && value<unsigned>(r+0x134)!=focus[11])) return false;
        unsigned label=value<unsigned>(t+0x198);
        for(unsigned k=expected;k<5;++k)
            if(label==labels[k] || (k==4 && (label==0x7e91cb52 || label==0xd5605a54 || label==0x6df31cf2))) {
                ++matched; expected=k+1; label=labels[k]; break;
            }
        if(i+2==total) { v.jewelry=r; v.jewelryIndex=int(i); }
        if(i+1==total) { v.watches=r; v.watchIndex=int(i); v.lastLabel=label; }
        Box& b=v.rows[i];
        if (!copy(r+0x118,b) || !(b.width>0 && b.height>0 && b.left>=0 && b.top>=0 &&
            b.left+b.width<=v.width && b.top+b.height*(i+1==total?2:1)<v.height &&
            (!i || b.top>v.rows[i-1].top))) return false;
    }
    return matched>=4;
}

// The runner allocates the shop controllers in the game's primary heap.
// Locate aligned vtables incrementally. Cache the controller while the menu
// is open, including visits to sibling tabs.
bool locate(View& v) {
    const Addr base = reinterpret_cast<Addr>(getGameBase());
    static Addr active=0, scan=0x130000000ull;
    static ULONGLONG next=0;
    static std::array<Addr,32768> block;
    if (!base) return false;
    if(active && inspect(base,active,v)) return true;
    active=0;
    unsigned end=pad::serial.load();
    for(unsigned i=0;i<128 && i<end;++i) {
        Addr c=pad::recent[(end-1-i)%128].load();
        if(c && inspect(base,c,v)) { active=c; return true; }
    }
    // Include controllers built before the plugin was registered.
    static bool scanned=false;
    if(shared().factory.load() && scanned) return false;
    if (GetTickCount64()<next) return false;
    for (int n=0;n<48;++n) {
        const Addr start=scan;
        scan+=sizeof(block);
        if (scan>=0x149400000ull) {scan=0x130000000ull; scanned=true; next=GetTickCount64()+500;}
        if (!copy(start,block)) continue;
        for (size_t i=0;i<block.size();i+=2) {
            if (block[i]!=base+controllerVT) continue;
            const Addr candidate=start+i*8;
            pad::recent[pad::serial.fetch_add(1)%128].store(candidate);
            if (inspect(base,candidate,v)) {
                active=candidate;
                return true;
            }
        }
    }
    return false;
}

