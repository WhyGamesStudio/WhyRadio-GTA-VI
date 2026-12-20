#include "wheel.hpp"
#include "image.hpp"
static vise_gameui_api_v1 ui{};
static const vise_host_api_v1* hostApi=nullptr;
static vise_handle_t tickId{};
static thread* playerThread=nullptr;
static bool halted=false;
static u64 lastSong=0;
u32 label(const string& str){
    u32 key=0;
    if(str.empty()||str.size()>255||ui.text_key(ui.ctx,str.c_str(),&key)!=VISE_OK)return 0;
    return key;
}
bool artwork(Station& s){
    if(s.art.empty()){note("No artwork: %s",s.name.c_str());return false;}
    auto file=cache/(s.key+".png");
    if(!makeTile(s.art,file)){
        note("Failed to copy artwork: %s",s.name.c_str());return false;
    }
    const auto result=ui.picture_load(ui.ctx,utf(file).c_str(),s.key.c_str(),&s.picture);
    if(result!=VISE_OK||!s.picture){note("VISE error %d loading artwork for %s",int(result),s.name.c_str());return false;}
    s.texture=joaat32(s.key);
    note("Artwork %s: %016llx",s.name.c_str(),s.picture);return true;
}
bool prepare(){
    using GetUI=int(VISE_CALL*)(void*,uint32_t);
    auto api=(GetUI)GetProcAddress(GetModuleHandleW(L"vise_core.dll"),"vise_core_get_gameui_api");
    if(!api||!api(&ui,sizeof ui)||ui.version!=1||!ui.ctx||!ui.text_key||!ui.picture_load)return false;
    for(auto& s:stations){
        if(!s.label)s.label=label(s.name);
        if(!s.label)return false;
    }
    for(auto& s:stations)artwork(s);
    pool=(Byte*)VirtualAlloc(nullptr,0x1000*(MaxStations+1),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!pool||!installHooks()){note("Incompatible radio interface or conflicting mod");halted=true;return false;}
    return true;
}
void updateLines(u64 song, const vise::NativeHandle& car){
    if(song!=lastSong){
        carLo=0;carHi=0;
        auto oldTitle=titleKey.exchange(0),oldArtist=artistKey.exchange(0);
        if(ui.text_key_release){
            if(oldTitle)ui.text_key_release(ui.ctx,oldTitle);
            if(oldArtist)ui.text_key_release(ui.ctx,oldArtist);
        }
        lastSong=song;
        if(song){
            int ix=stationIndex(u32(song>>32));
            if(ix>=0&&u32(song)-1<stations[ix].tracks.size()){
                auto& t=stations[ix].tracks[u32(song)-1];
                titleKey=label(t.title);artistKey=label(secondLine(t));
            }
        }
    }
    carLo=song?car.lo:0;carHi=song?car.hi:0;
}
void poll(){
    if(halted)return;
    auto now=GetTickCount64();
    if(!visible){
        static int attempts=0;static u64 next=0;
        if(now<next)return;
        next=now+1000;
        if(++attempts>90){note("VISE or stock station list unavailable. Check for other radio mods.");halted=true;return;}
        if(!base){
            vise_target_image_info_v1 image{};
            if(vise::Host(hostApi).target_image(&image)!=VISE_OK)return;
            if(!image.base_address||image.coff_timestamp!=0x6af783d4||image.image_size!=184995840||
                !image.build.data||string_view(image.build.data,image.build.len)!="1.0.2.1"){
                note("Unsupported build. Station registration cancelled.");halted=true;return;
            }
            base=(Byte*)image.base_address;
        }
        if(!pool&&!prepare()){
            if(attempts==1||attempts%10==0)note("Waiting for VISE, text or artwork. Attempt %d, API %u",attempts,ui.size);
            return;
        }
        int result=tryPublish();
        if(result<0){note("Incompatible radio layout");halted=true;return;}
        if(!result){
            if(attempts==1||attempts%10==0)note("Waiting for stock stations. Attempt %d",attempts);
            return;
        }
        note("Wheel registered. %zu custom stations. Total visible: %u",stations.size(),get<u32>(installed,0x964));
        playerThread=new thread(worker);
    }
    if(get<Byte*>(base,Manager)!=installed){
        requested=-1;updateLines(0,{});return;
    }
    vise::game::NativeInvoker inv(hostApi);
    const auto ped=inv.call<vise::NativeHandle>(N::PLAYER::PLAYER_PED_ID);
    vise::NativeHandle car{};
    if(ped.valid())car=inv.call<vise::NativeHandle>(N::PED::GET_VEHICLE_PED_IS_USING,ped,false);
    static GameClock clock;
    auto gameTime=inv.call<int32_t>(N::MISC::GET_GAME_TIMER);
    broadcastMs=clock.sample(u32(gameTime),now);
    static RadioSelector selection;
    GameRadio radio{inv};
    const auto rx=selection.read(radio,ped,car,wheelQuery.recent(now),now,clock.running(now));
    const int active=rx.selected();
    static Source lastSource=Source::none;
    static u32 lastId=0;
    if(lastSource!=rx.source||lastId!=rx.station){
        if(active>=0)note("Output %s | %s",rx.source==Source::vehicle?"vehicle":
                          rx.source==Source::wearable?"headphones":"personal radio",stations[active].name.c_str());
        else if(stationIndex(lastId)>=0)note("Custom radio no longer selected");
        lastSource=rx.source;lastId=rx.station;
    }
    requested=active;heartbeat=now;
    u64 track=playing.load();
    updateLines(active>=0&&stations[active].id==u32(track>>32)?track:0,rx.device);
}
void VISE_CALL onTick(void*,double){
    try{poll();}catch(...){requested=-1;halted=true;note("Radio update failed. Restart the game.");}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    if(!host||host->abi_major!=1||host->abi_minor<2)return VISE_ERR_ABI_MISMATCH;
    if(vise::fill_info(info,"WhyRadio","0.4.0","WhyRadio")!=VISE_OK)return VISE_ERR_INVALID_ARG;
    info->abi_minor=min(info->abi_minor,host->abi_minor);
    hostApi=host;
    try{
        PWSTR documents=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_Documents,0,nullptr,&documents)))return VISE_ERR_INTERNAL;
        root=fs::path(documents)/L"Radios-GTA-VI";CoTaskMemFree(documents);
        fs::create_directories(root);
        wchar_t exe[4096]{};
        GetModuleFileNameW(nullptr,exe,4096);
        auto runner=fs::path(exe).parent_path();
        cache=runner/L"scripts"/L"WhyRadio";
        if(fs::exists(runner/L"WhyRadioHost"/L"vise.ini")&&GetModuleHandleW(L"WhyRadioHost.asi"))cache=runner/L"WhyRadioHost"/L"scripts"/L"WhyRadio";
        note("WhyRadio 0.4.0 | VISE %u.%u",unsigned(host->abi_major),unsigned(host->abi_minor));
        if(fs::exists(runner/L"plugins"/L"gta6-custom-radio.asi")||GetModuleHandleW(L"gta6-custom-radio.asi")){
            note("Disable GTA6 Custom Radio in the launcher before using WhyRadio.");return VISE_OK;
        }
        discover();
        if(stations.empty()){note("Add local tracks or playlists and restart the game.");return VISE_OK;}
        fs::create_directories(cache);
        volume=clamp(int(GetPrivateProfileIntW(L"WhyRadio",L"Volume",38,(root/L"WhyRadio.ini").c_str())),0,100)/100.f;
        // The game may retain receiver pointers and callbacks for the entire session.
        HMODULE pin{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&onTick,&pin))return VISE_ERR_INTERNAL;
        return vise::Host(host).register_tick(onTick,nullptr,&tickId);
    }catch(...){return VISE_ERR_INTERNAL;}
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host){
    if(tickId.id)vise::Host(host).unregister_tick(tickId);
    requested=-1;done=true;
    if(playerThread){playerThread->join();delete playerThread;playerThread=nullptr;}
    visible=false;stopHooks();
}
