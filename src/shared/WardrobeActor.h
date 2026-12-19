#pragma once
// 1794606036: type 3 pool. +34 bit 0 is IS_ENTITY_VISIBLE (3c2be39).
struct Actor {
    Addr vt;
    unsigned char pad0[24];
    Addr model;
    unsigned char pad1[8];
    unsigned char type,pad2[3],flags,pad3[59];
    float x,y,z;
    int16_t tileX,tileY;
    unsigned char pad4[28];
    unsigned id;
    unsigned char tail[96];
};
static_assert(sizeof(Actor)==256 && offsetof(Actor,id)==0x9c);
bool match(const Actor& a,const Actor& b,unsigned i) {
    if(!a.vt || !a.model || a.type!=3 || b.vt!=a.vt || b.type!=3 ||
       b.model!=a.model || !(b.flags&1) || !b.id || (b.id&0xffff)!=i) return false;
    float dx=b.x-a.x+32.f*(b.tileX-a.tileX),dy=b.y-a.y+32.f*(b.tileY-a.tileY),dz=b.z-a.z;
    return dx*dx+dy*dy+dz*dz<9.f;  // Chapter 3 safehouse: the copy stood 2.09 m away
}
int findActor(const Actor* pool,unsigned n,unsigned player,bool report=false) {
    if(player>=n || (pool[player].flags&1)) return -1;
    int found=-1;
    unsigned matches=0, sameModel=0, visible=0, validSlot=0;
    float nearestDistanceSquared=-1.f;
    for(unsigned i=0;i<n;++i) {
        if(i==player) continue;
        const Actor& a=pool[player];
        const Actor& b=pool[i];
        if(report && a.vt && a.model && b.vt==a.vt && b.type==3 && b.model==a.model) {
            ++sameModel;
            if(b.flags&1) {
                ++visible;
                if(b.id && (b.id&0xffff)==i) {
                    ++validSlot;
                    const float dx=b.x-a.x+32.f*(b.tileX-a.tileX);
                    const float dy=b.y-a.y+32.f*(b.tileY-a.tileY);
                    const float dz=b.z-a.z;
                    const float distance=dx*dx+dy*dy+dz*dz;
                    if(distance>=0.f && (nearestDistanceSquared<0.f || distance<nearestDistanceSquared))
                        nearestDistanceSquared=distance;
                }
            }
        }
        if(!match(a,b,i)) continue;
        ++matches;
        found=int(i);
        if(!report && matches>1) return -1;
    }
    if(report) {
        char line[180];
        std::snprintf(line,sizeof(line),ROW_LOG ": wardrobe pool: same model=%u visible=%u valid slots=%u within range=%u nearest squared=%.2f",
            sameModel,visible,validSlot,matches,double(nearestDistanceSquared));
        logLine(line);
    }
    return matches==1?found:-1;
}
// Some runners reserve the whole pool but leave unused pages uncommitted.
bool readSmallChunks(Addr data,Actor (&snapshot)[600],const char** failure=nullptr) {
    constexpr unsigned chunkSize=16;
    const auto fail=[failure](const char* reason) {
        if(failure) *failure=reason;
        return false;
    };
    for(unsigned start=0;start<600;start+=chunkSize) {
        Actor chunk[chunkSize];
        const unsigned remaining=600-start;
        const Addr address=data+start*sizeof(Actor);
        if(remaining>=chunkSize && copy(address,chunk)) {
            std::memcpy(snapshot+start,chunk,sizeof(chunk));
            continue;
        }
        for(unsigned i=0;i<chunkSize && i<remaining;++i) {
            const Addr slot=address+i*sizeof(Actor);
            Actor& actor=snapshot[start+i];
            if(copy(slot,actor)) continue;
            MEMORY_BASIC_INFORMATION region{};
            if(!VirtualQuery(reinterpret_cast<const void*>(slot),&region,sizeof(region)))
                return fail("ped pool slot memory query failed");
            const Addr offset=slot-Addr(region.BaseAddress);
            if(region.State!=MEM_FREE && region.State!=MEM_RESERVE)
                return fail("committed ped pool slot unreadable");
            if(offset>=region.RegionSize || region.RegionSize-offset<sizeof(Actor))
                return fail("unreadable ped pool slot crosses a memory region boundary");
            // The entire slot is uncommitted. Nothing there can match the player.
            actor={};
        }
    }
    return true;
}
struct Guard {
    Addr lock=Addr(getGameBase())+0xaad44e0;
    Guard(){game<void(*)(Addr)>(0x4b40)(lock);}
    ~Guard(){game<void(*)(Addr)>(0x4d9dab0)(lock);}
};
Ped wardrobeActor(Ped player, const char*& lookup,bool report=false) {
    lookup = "invalid player or ped pool";
    static Ped cached{};
    Guard guard;
    auto resolve=game<Addr(*)(Ped*)>(0x350170);
    Addr base=Addr(getGameBase()), real=resolve(&player);
    struct Pool { Addr data; unsigned stride,n; } pool{};
    if(!real || real!=value<Addr>(base+0xab56e38) ||
       !copy(value<Addr>(base+0xabbe7d8),pool) || !pool.data ||
       pool.stride!=sizeof(Actor) || pool.n!=600 || real<pool.data ||
       (real-pool.data)%sizeof(Actor) || (real-pool.data)/sizeof(Actor)>=pool.n) return {};
    unsigned index=unsigned((real-pool.data)/sizeof(Actor));
    Actor a{},b{};
    lookup = "player slot unreadable or mismatched";
    if(!copy(real,a) || (a.id&0xffff)!=index) return {};
    if(a.flags&1) { lookup = "visible player"; return player; }
    if(cached.valid()) {
        Addr addr=resolve(&cached);
        if(addr && copy(addr,b) && (b.id&0xffff)<pool.n &&
           addr==pool.data+(b.id&0xffff)*sizeof(Actor) && match(a,b,b.id&0xffff)) {
            lookup = "cached wardrobe actor";
            return cached;
        }
        cached={};
    }
    static Actor snapshot[600];
    // Chapter 3 was verified on Vodka with the original full-pool path.
    static const bool vodka=pad::isRunner(L"vodka.exe");
    const bool fullRead = copy(pool.data,snapshot);
    if(!fullRead) {
        lookup = "full ped pool read unavailable";
        if(vodka || !readSmallChunks(pool.data,snapshot,&lookup)) return {};
    }
    int chosen=findActor(snapshot,pool.n,index,report);
    lookup = fullRead ? "full pool read: no unique match" : "chunked pool read: no unique match";
    if(chosen<0) return {};
    Addr target=pool.data+chosen*sizeof(Actor);
    // Same handle conversion as PLAYER_PED_ID (5172957).
    alignas(16) Ped out{};
    game<void(*)(Addr,Ped*,unsigned)>(0x2a6520)(target,&out,2);
    lookup = "wardrobe actor handle failed validation";
    if(!out.valid() || resolve(&out)!=target) return {};
    lookup = fullRead ? "full pool read: wardrobe actor matched" : "chunked pool read: wardrobe actor matched";
    cached=out;
    return out;
}
