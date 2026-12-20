#pragma once
// Scarlett 1.0.2.1, layout documented by VISE ui/radio.md and kunaiss (see THIRD_PARTY_NOTICES).
#include "library.hpp"
#include "receiver.hpp"
struct Tile{
    u32 station,label;
    u64 image;
    u32 texture,reserved;
};
static_assert(sizeof(Tile)==24);
constexpr size_t Asset=0x700,Manager=0xAB5CDF8;
template<class T>T get(const Byte* p,size_t off){T x;memcpy(&x,p+off,sizeof x);return x;}
template<class T>void put(Byte* p,size_t off,T x){memcpy(p+off,&x,sizeof x);}
static Byte* base=nullptr;
static atomic<bool> visible{false};
static atomic<u64> carLo{0},carHi{0};
static atomic<u32> titleKey{0},artistKey{0};
static void* (__fastcall* originalLookup)(void*,u32,u32);
using TextFn=u32(__fastcall*)(const u64*);
static TextFn originalTitle,originalArtist;
void* __fastcall lookup(void* store,u32 hash,u32 type){
    if(type==0x36&&visible.load()){
        int i=stationIndex(hash);
        if(i>=0)return stations[i].object+Asset;
    }
    return originalLookup(store,hash,type);
}
u32 songLine(const u64* car,TextFn original,atomic<u32>& key){
    wheelQuery.observe(car);
    if(car&&(car[0]||car[1])&&car[0]==carLo&&car[1]==carHi){
        return key.load(); // Empty artist must not fall through to a stock title.
    }
    return original(car);
}
u32 __fastcall songTitle(const u64* car){return songLine(car,originalTitle,titleKey);}
u32 __fastcall songArtist(const u64* car){return songLine(car,originalArtist,artistKey);}
constexpr size_t meta=0x4E7E0F0,title=0x4C0BBD0,artist=0x4C0BD00;
constexpr size_t lockAddr=0x4B40,unlockAddr=0x4D9DAB0,lockObj=0xAAD44E0;
static bool hooked=false;
void stopHooks(){
    if(!hooked)return;
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();hooked=false;
}
bool installHooks(){
    const Byte m[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x45,0x31,0xc9,0x44,0x89,0xc7,0x48,0x89,0xcb};
    const Byte s[]={0x56,0x48,0x83,0xec,0x50,0x48,0x8b,1,0x48,0x8b,0x49,8,0x48,0x89,0x44,0x24,0x28};
    const Byte l[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x28,0x8b,0x69,0x1c};
    const Byte u[]={0x48,0x8b,1,0xff,0x49,0x10,0x75,0x2a,0x49,0xb8,0,0,0,0,0xff,0xff};
    if(memcmp(base+meta,m,sizeof m)||memcmp(base+lockAddr,l,sizeof l)||memcmp(base+unlockAddr,u,sizeof u))return false;
    if(MH_Initialize()!=MH_OK)return false;
    hooked=true;
    if(MH_CreateHook(base+meta,(void*)lookup,(void**)&originalLookup)!=MH_OK){stopHooks();return false;}
    if(memcmp(base+title,s,sizeof s)||memcmp(base+artist,s,sizeof s)||
       MH_CreateHook(base+title,(void*)songTitle,(void**)&originalTitle)!=MH_OK||
       MH_CreateHook(base+artist,(void*)songArtist,(void**)&originalArtist)!=MH_OK)
        note("Track labels unavailable or in use by another plugin");
    if(MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){stopHooks();return false;}
    return true;
}
bool isTemplate(Byte* p){
    if(!p||get<Byte*>(p,0)!=p||get<Byte*>(p,0x18)!=p+0x20||
       get<Byte*>(p,0x190)!=p+0x198||get<Byte*>(p,0x268)!=p+0x270)return false;
    auto a=get<Byte*>(p,0x360);
    return a&&a[0]==16&&!(a[1]&0x3c)&&get<u32>(a,8);
}
// Only immutable configuration is shared. Each receiver owns its playback state,
// descriptor, inline containers and identifier. Audio is supplied by our player.
void receiver(Byte* dst,Byte* model,u32 id){
    memset(dst,0,0x1000);memcpy(dst,model,0x668);
    for(size_t off=0;off<0x668;off+=8){
        u64 addr=get<u64>(dst,off);
        if(addr>=u64(model)&&addr<u64(model)+0x668)put(dst,off,dst+(addr-u64(model)));
    }
    put(dst,0x14,0u);memset(dst+0x20,0,0x100);
    put(dst,0x120,10u);memset(dst+0x124,0,12);
    memset(dst+0x330,0,0x30);put(dst,0x330,0xffffffffu);
    put(dst,0x340,127u);put(dst,0x348,127u);
    memset(dst+0x368,0,0x38);put(dst,0x3a0,-1.0);
    put(dst,0x3c0,u64(0));put(dst,0x3d8,u64(0));
    memset(dst+0x3e7,0,0x60a-0x3e7);put(dst,0x61c,0xffffffffu);
    memcpy(dst+Asset,get<Byte*>(model,0x360),0x38);
    put(dst,Asset+8,id);put(dst,0x360,dst+Asset);
}
static Byte* installed=nullptr;
static Byte* pool=nullptr;
// Called under the VISE title lock. The new records are prepared before the list
// is changed. The original UI table and every stock receiver are retained.
bool publish(Byte* mgr){
    if(!mgr||!pool||stations.empty()||stations.size()>MaxStations)return false;
    const u32 total=get<u32>(mgr,0x840), wheel=get<u32>(mgr,0x964), n=u32(stations.size());
    if(total!=141||wheel<10||wheel>24||wheel+n>40)return false;
    auto old=get<Tile*>(mgr,8);
    auto count=get<uint16_t>(mgr,0x10);
    if(!old||count<wheel||count>64||get<uint16_t>(mgr,0x12)<count)return false;
    auto list=(Byte**)(mgr+0x40);
    Byte* donor=nullptr;
    for(u32 i=0;i<total;++i){
        if(!list[i])return false;
        if(!donor&&i>0&&i<wheel&&list[i]!=get<Byte*>(mgr,0xf60)&&isTemplate(list[i]))donor=list[i];
    }
    if(!donor)return false;
    auto tiles=(Tile*)(pool+MaxStations*0x1000);
    memcpy(tiles,old,sizeof(Tile)*count);
    for(u32 i=0;i<n;++i){
        auto& s=stations[i];if(!s.label)return false;
        for(int k=0;k<count;++k)if(tiles[k].station==s.id)return false;
        s.object=pool+0x1000*i;
        receiver(s.object,donor,s.id);
        auto& tile=tiles[count+i];
        tile={s.id,s.label,s.picture,s.texture,0};
        if(!s.picture)for(int k=0;k<count;k++)if(old[k].station==0xfd094486)tile.image=old[k].image;
    }
    if(get<u32>(mgr,0x840)!=total||get<u32>(mgr,0x964)!=wheel||get<Tile*>(mgr,8)!=old)return false;
    put(mgr,8,tiles);put(mgr,0x12,uint16_t(count+n));put(mgr,0x10,uint16_t(count+n));
    memmove(list+wheel+n,list+wheel,sizeof(Byte*)*(total-wheel));
    for(u32 i=0;i<n;++i)list[wheel+i]=stations[i].object;
    installed=mgr;visible=true;
    put(mgr,0x840,total+n);put(mgr,0x964,wheel+n);mgr[0x978]=1;
    return true;
}
int tryPublish(){
    bool ok=false;
    __try{
        auto m=get<Byte*>(base,Manager);
        if(!m)return 0;
        ((void(*)(void*))(base+lockAddr))(base+lockObj);
        __try{if(m==get<Byte*>(base,Manager))ok=publish(m);}
        __finally{((void(*)(void*))(base+unlockAddr))(base+lockObj);}
    }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
    return ok?1:0;
}
