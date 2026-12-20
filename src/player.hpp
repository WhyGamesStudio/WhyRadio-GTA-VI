#pragma once
// Only this worker owns decoder state. Stations that are not tuned use no
// audio device. Their current slot is computed from the same game timer.
static bool measureTrack(Track& t,M4A& reader){
    t.media=lower(t.path.extension().wstring())==L".m4a"||mp4Content(t.path);
    if(t.media)return reader.measure(t);
    ma_decoder d{};
    if(ma_decoder_init_file_w(t.path.c_str(),nullptr,&d)!=MA_SUCCESS)return false;
    ma_uint64 frames=0;
    t.rate=d.outputSampleRate;
    if(t.rate&&ma_decoder_get_length_in_pcm_frames(&d,&frames)==MA_SUCCESS&&frames<=864000ULL*t.rate)
        t.ms=frames*1000/t.rate;
    ma_decoder_uninit(&d);
    return t.ms>0;
}
struct Player {
    M4A stream;
    ma_engine engine{};
    ma_sound sound{};
    array<Schedule,MaxStations> clocks{};
    bool opened=false,ready=false;
    int current=-1;
    AirTime slot{};
    u64 nextCheck=0,waitUntil=0;
    u32 salt=0;
    bool init(bool offline=false){
        ma_engine_config config=ma_engine_config_init();
        if(offline){config.noDevice=MA_TRUE;config.channels=2;config.sampleRate=48000;}
        ready=ma_engine_init(&config,&engine)==MA_SUCCESS;
        return ready;
    }
    void index(u32 seed){
        salt=seed;
        M4A probe;
        for(size_t i=0;i<stations.size();++i){
            auto& s=stations[i];
            for(auto& t:s.tracks){
                if(done)return;
                if(!measureTrack(t,probe))note("Skipping track with unknown duration: %s",utf(t.path).c_str());
            }
            clocks[i].init(s,salt);
            note("Schedule %s | %zu tracks, %llu ms",s.name.c_str(),clocks[i].valid.size(),clocks[i].duration);
        }
    }
    void close(){
        playing=0;
        if(opened)ma_sound_uninit(&sound);
        stream.release();opened=false;slot={};
    }
    bool start(const Track& t,u64 offset){
        u64 cursor=t.rate*offset/1000;
        if(t.media)opened=stream.start(t.path,cursor,&engine,&sound);
        else{
            opened=ma_sound_init_from_file_w(&engine,t.path.c_str(),MA_SOUND_FLAG_STREAM|
                MA_SOUND_FLAG_NO_SPATIALIZATION,nullptr,nullptr,&sound)==MA_SUCCESS;
            if(opened&&cursor&&ma_sound_seek_to_pcm_frame(&sound,cursor)!=MA_SUCCESS)return false;
        }
        if(!opened)return false;
        ma_sound_set_volume(&sound,volume);
        return ma_sound_start(&sound)==MA_SUCCESS;
    }
    void update(int target,u64 now){
        if(current!=target){close();current=target;waitUntil=0;}
        if(target<0||now<waitUntil)return;
        auto& s=stations[target];auto& clock=clocks[target];
        for(int attempt=0;attempt<4;++attempt){
            AirTime onAir=clock.at(s,now);
            if(onAir.index==SIZE_MAX)return;
            auto& t=s.tracks[onAir.index];
            if(opened&&slot.index==onAir.index&&slot.cycle==onAir.cycle){
                bool alive=stream.active?stream.pump():!ma_sound_at_end(&sound);
                if(!alive){
                    close();
                    // A slightly padded container may end before its advertised duration.
                    if(t.ms-onAir.offset<=400){waitUntil=now+t.ms-onAir.offset;return;}
                }else if(now<nextCheck)return;
                else{
                    nextCheck=now+1500;
                    ma_uint64 frame=0;
                    if(stream.active)frame=stream.position();
                    else if(ma_sound_get_cursor_in_pcm_frames(&sound,&frame)!=MA_SUCCESS)return;
                    const u64 actual=frame*1000/t.rate;
                    if(actual<=onAir.offset+650&&onAir.offset<=actual+650)return;
                }
            }
            close();
            if(start(t,onAir.offset)){
                slot=onAir;nextCheck=now+1500;
                playing=(u64(s.id)<<32)|u32(slot.index+1);
                note("Tuned to %s | %s | +%llu ms",s.name.c_str(),utf(t.path.filename()).c_str(),slot.offset);
                return;
            }
            close();
            note("Playback failed, removing track from rotation: %s",utf(t.path).c_str());
            t.ms=0;clock.init(s,salt);
        }
        waitUntil=now+250;
    }
    ~Player(){close();if(ready)ma_engine_uninit(&engine);}
};
void worker(){
    try{
        Player p;
        p.index(u32(GetTickCount64())^GetCurrentProcessId());
        while(!done){
            int target=GetTickCount64()-heartbeat.load()<500?requested.load():-1;
            if(target!=-1&&!p.ready&&!p.init()){note("Audio device unavailable");return;}
            const auto now=broadcastMs.load();
            // Roll every station at the boundary even while the radio is off.
            for(size_t i=0;i<stations.size();++i){
                auto& schedule=p.clocks[i];
                if(schedule.duration&&schedule.cycle!=now/schedule.duration)
                    schedule.at(stations[i],now);
            }
            p.update(target,now);
            Sleep(20);
        }
    }catch(...){playing=0;note("Radio player failed.");}
}
