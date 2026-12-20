#pragma once
// Only copy the handle supplied by the existing title/artist callbacks.
// Native calls and all validation stay on the VISE tick thread.
using RadioHandle=vise::NativeHandle;
struct WheelQuery {
    SRWLOCK lock=SRWLOCK_INIT;
    RadioHandle handle{};
    u64 time=0;
    void observe(const u64* h){
        if(!h||!(h[0]|h[1])||!TryAcquireSRWLockExclusive(&lock))return;
        handle={h[0],h[1]};time=GetTickCount64();
        ReleaseSRWLockExclusive(&lock);
    }
    RadioHandle recent(u64 now){
        AcquireSRWLockShared(&lock);
        auto result=time&&now>=time&&now-time<1500?handle:RadioHandle{};
        ReleaseSRWLockShared(&lock);
        return result;
    }
};
static WheelQuery wheelQuery;

enum class Source { none, vehicle, personal, wearable };
struct Reception {
    Source source=Source::none;
    RadioHandle device{};
    u32 station=0;
    int selected()const{return station?stationIndex(station):-1;}
};

struct GameRadio {
    vise::game::NativeInvoker& api;
    bool seated(RadioHandle ped,RadioHandle vehicle){
        return api.call<bool>(N::PED::IS_PED_IN_VEHICLE,ped,vehicle,false);
    }
    bool bicycle(RadioHandle car){
        auto model=api.call<u32>(N::ENTITY::GET_ENTITY_MODEL,car);
        return model&&api.call<bool>(N::VEHICLE::IS_THIS_MODEL_A_BICYCLE,model);
    }
    bool worn(RadioHandle h,RadioHandle ped){
        return h.valid()&&h!=ped&&api.call<bool>(N::ENTITY::DOES_ENTITY_EXIST,h)
          &&api.call<bool>(N::ENTITY::IS_ENTITY_AN_OBJECT,h)
          &&api.call<bool>(N::ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY,h,ped);
    }
    bool on(RadioHandle h){return api.call<bool>(N::AUDIO::_GET_ENTITY_RADIO_IS_ON,h,false);}
    bool personalOn(){return api.call<bool>(N::AUDIO::_GET_LOCAL_PLAYER_RADIO_IS_ON);}
    u32 playerStation(){return api.call<u32>(N::AUDIO::_GET_PLAYER_RADIO_STATION_HASH);}
    u32 entityStation(RadioHandle h){
        auto id=api.call<u32>(N::AUDIO::_GET_ENTITY_RADIO_STATION,h);
        return id?id:api.call<u32>(N::AUDIO::_GET_ENTITY_TUNED_RADIO_STATION,h);
    }
};

struct RadioSelector {
    RadioHandle owner{},vehicle{},wearable{};
    bool bike=false;
    u64 inspectAt=0;
    template<class API>
    Reception read(API& api,RadioHandle ped,RadioHandle car,RadioHandle query,u64 now,bool running){
        if(ped!=owner){
            owner=ped;wearable={};vehicle={};inspectAt=0;
        }
        if(!running||!ped.valid())return {};
        if(car!=vehicle){
            vehicle=car;bike=car.valid()&&api.bicycle(car);
        }
        // A switched-off car must not inherit a stale personal station.
        if(car.valid()&&!bike&&api.seated(ped,car)){
            wearable={};inspectAt=0;
            if(!api.on(car))return {};
            auto id=api.playerStation();
            return {Source::vehicle,car,id?id:api.entityStation(car)};
        }
        // Some wheels address an equipped radio, others address the local player.
        // Never take ownership of a nearby car or a freestanding speaker.
        if(now>=inspectAt){
            inspectAt=now+100;
            if(wearable.valid()&&!api.worn(wearable,ped))wearable={};
            if(query.valid()&&query!=car&&query!=ped&&query!=wearable&&api.worn(query,ped))
                wearable=query;
        }
        if(wearable.valid()&&api.on(wearable)){
            auto id=api.entityStation(wearable);
            if(id)return {Source::wearable,wearable,id};
        }
        const bool local=api.personalOn();
        if(local){
            auto id=api.playerStation();
            if(id)return {Source::personal,ped,id};
        }
        // Also handle a receiver exposed directly on the player character.
        if(api.on(ped))return {Source::personal,ped,api.entityStation(ped)};
        return {};
    }
};
