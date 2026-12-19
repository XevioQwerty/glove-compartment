#pragma once
// Build 1794606036. Refresh the game's own Watches visuals. The controller
// keeps its real cursor and the game still owns all icons and localization.
struct WatchStyle {
    Addr node;
    unsigned selected,normal;
    Addr expected;
    bool apply(bool dim,void (*refresh)(Addr,bool)) const {
        auto key=reinterpret_cast<volatile LONG*>(node+0x12c);
        if(dim && value<Addr>(node+0x88)==expected) return true;
        if(!dim && value<Addr>(node+0x88)!=expected) return true;
        if(dim) {
            if(unsigned(InterlockedCompareExchange(key,LONG(normal),LONG(selected)))!=selected) return false;
            refresh(node,false);
            InterlockedCompareExchange(key,LONG(selected),LONG(normal));
        } else refresh(node,false);
        return (value<Addr>(node+0x88)==expected)==dim;
    }
};
bool styleWatches(const View& v,bool dim) {
    if(v.cursor!=v.watchIndex || !v.watches || !v.jewelry) return false;
    uint64_t sig;
    if(!readGame(0x669ef0,sig) || sig!=0xd38928ec83485356ull ||
       !readGame(0x669f90,sig) || sig!=0x4853575656415741ull ||
       !readGame(0x4b40,sig) || sig!=0x5355575656415741ull ||
       !readGame(0x4d9dab0,sig) || sig!=0x2a751049ff018b48ull) return false;
    preview::Guard lock;
    Addr base=Addr(getGameBase());
    WatchStyle pair[2]={{0,0x4f96f920,0xd8b16220,0},{0,0x21124c9d,0x0cfb5798,0}};
    for(unsigned i=0;i<2;i++) {
        auto& s=pair[i];
        s.node=child(v.watches,3*i);
        Addr ref=child(v.jewelry,3*i);
        Addr vt=base+(i?0x61a2c90:0x61a0f90);
        if(!s.node || !ref || value<Addr>(s.node)!=vt || value<Addr>(ref)!=vt ||
           value<Addr>(s.node+0x70)!=v.watches || value<Addr>(ref+0x70)!=v.jewelry ||
           value<unsigned>(s.node+0x12c)!=s.selected || value<unsigned>(ref+0x12c)!=s.normal)
            return false;
        s.expected=value<Addr>(ref+0x88);
        if(!s.expected) return false;
    }
    auto refresh=preview::game<void(*)(Addr,bool)>(0x669ef0);
    bool bg=pair[0].apply(dim,refresh);
    bool text=pair[1].apply(dim,refresh);
    if(dim && (!bg || !text)) {
        for(auto& s:pair) s.apply(false,refresh);
        return false;
    }
    return bg && text;
}
// Where this plugin's row goes, and which row is highlighted.
struct Place { float x,top,width,height; bool focus; };
Place place(const View& v) {
    const Box& last=v.rows[v.watchIndex];
    const int slot=pad::state.load()>>8, above=previousSlot(ROW_SLOT);
    const bool any=slot!=0;
    int ordinal=1;
    for(int s=1;s<ROW_SLOT;++s) ordinal+=present(s);
    Place p;
    p.focus=slot==ROW_SLOT;
    p.x=last.left/v.width;
    p.width=last.width/v.width;
    p.height=last.height/v.height;
    const float pitch=(last.top-v.rows[0].top)/float(v.watchIndex);
    p.top=(last.top+pitch*float(ordinal))/v.height;
    const unsigned line=0xffffff49;
    if(!above) {
        // The first extra row keeps the stock highlight in step for all.
        static bool was=false;
        bool styled=false;
        if(any || was) styled=styleWatches(v,any);
        if(any!=was) logLine(styled?ROW_LOG ": native last-row style refreshed":ROW_LOG ": native last-row style unavailable");
        was=any;
        if(any && !styled) {
            drawRect(p.x,last.top/v.height,p.width,p.height,0x282838ff);
            if(v.lastLabel==labels[4])
                drawText("Watches",p.x+p.width*.033f,last.top/v.height+p.height*.20f,p.height*.39f,0xffffffff,0);
        }
        if(any) drawRect(p.x,last.top/v.height,p.width,1.f/v.height,line);
    }
    // The native rows overlap by the separator's height. Suppress the
    // divider on either edge of the current highlight.
    const bool lit=above?slot==above:!any && v.cursor==v.watchIndex;
    if(!p.focus && !lit) drawRect(p.x,p.top,p.width,1.f/v.height,line);
    return p;
}
// Call once per frame while Accessories is open. Returns this row's button.
Key enter(const View& v,bool& mine) {
    auto& s=shared();
    s.alive[ROW_SLOT].store(GetTickCount64());
#ifdef WARDROBE_TRACE
    static int lastCursor=-1;
    if(lastCursor!=v.cursor) { pad::trace('C',v.cursor,v.watchIndex,pad::state.load()); lastCursor=v.cursor; }
    pad::flushTrace();
#endif
    int now=pad::state.load();
    const int slot=now>>8;
    if(slot && (v.cursor!=v.watchIndex || !present(slot)))
        if(pad::state.compare_exchange_strong(now,pad::Off)) now=pad::Off;
    mine=(now>>8)==ROW_SLOT;
    if(!(now>>8)) {
        const int route=v.cursor==v.watchIndex?pad::Last:pad::Off;
        if(now==route || pad::state.compare_exchange_strong(now,route)) pad::expiry.store(GetTickCount64()+400);
        pad::suppressFallback(route);
        pad::suppressFrontend(route);
        return Key::None;
    }
    pad::suppressFallback(now&255);
    pad::suppressFrontend(now&255);
    const Key taken=mine?pad::event.exchange(Key::None):Key::None;
    if(taken!=Key::None) pad::trace('E',int(taken),ROW_SLOT,pad::state.load());
    return taken;
}
// After handling a button: stay here, or move to the neighbouring row.
void leave(bool stock,bool list,Key button) {
    if(!stock) { pad::set(list?pad::List:pad::Focus,ROW_SLOT); return; }
    const int to=button==Key::Up?previousSlot(ROW_SLOT):button==Key::Down?nextSlot(ROW_SLOT):0;
    if(to) { pad::event.store(Key::None); pad::set(pad::Focus,to); }
    else pad::set(pad::Last);
}
