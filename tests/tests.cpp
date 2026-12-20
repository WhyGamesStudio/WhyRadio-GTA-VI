#ifdef NDEBUG
#undef NDEBUG
#endif
#include "WhyRadio.cpp"
#include <cassert>
#include <iostream>
static u64 seq=100;
static void testReception(){
    RadioHandle ped{1,11},car{2,12},headset{3,13},speaker{4,14};
    auto first=stations[0].id,second=stations[1].id;
    struct Fake {
        bool inCar=false,carOn=false,local=false,attached=false,wornOn=false,pedOn=false,bike=false;
        u32 localId=0,carId=0,personalId=0;
        bool seated(RadioHandle,RadioHandle){return inCar;}
        bool bicycle(RadioHandle){return bike;}
        bool worn(RadioHandle h,RadioHandle){return attached&&h.lo==3;}
        bool on(RadioHandle h){return h.lo==2?carOn:h.lo==1?pedOn:wornOn;}
        bool personalOn(){return local;}
        u32 playerStation(){return localId;}
        u32 entityStation(RadioHandle h){return h.lo==2?carId:personalId;}
    } api;
    RadioSelector sel;
    u64 now=1000;
    auto tune=[&](RadioHandle v={},RadioHandle q={},bool run=true){
        return sel.read(api,ped,v,q,now+=200,run);
    };
    api.localId=first;
    assert(tune().selected()==-1);
    api.local=true;
    auto r=tune();assert(r.selected()==0&&r.source==Source::personal&&r.device==ped);
    api.localId=second;assert(tune().selected()==1);
    api.localId=1234;assert(tune().selected()==-1);
    api.localId=first;assert(tune({},{},false).selected()==-1);
    assert(tune(car).selected()==0);
    api.inCar=true;assert(tune(car).selected()==-1);
    api.carOn=true;api.localId=0;api.carId=second;
    assert(tune(car).selected()==1&&tune(car).device==car);
    api.local=false;assert(tune().selected()==-1);
    api.pedOn=true;api.personalId=first;assert(tune().selected()==0);
    api.pedOn=false;api.wornOn=true;api.attached=true;
    assert(tune({},speaker).selected()==-1);
    r=tune({},headset);assert(r.device==headset&&r.source==Source::wearable&&r.selected()==0);
    now+=5000;assert(tune().selected()==0);
    api.personalId=second;assert(tune().selected()==1);
    api.wornOn=false;assert(tune().selected()==-1);
    api.wornOn=true;api.attached=false;assert(tune().selected()==-1);
    api.local=true;api.localId=second;api.bike=true;
    assert(tune(car).source==Source::personal);
    assert(sel.read(api,{},{},headset,now+100,true).selected()==-1);
    puts("OK personal radio, wearable, off, pause, vehicle, bike, no speaker bleed");
}
static void testWheel(){
    for(auto& s:stations){s.label=++seq;s.picture=++seq;}
    Byte model[0x1000]{},mgr[0x1100]{};
    put(model,0,model);put(model,0x18,model+0x20);put(model,0x190,model+0x198);put(model,0x268,model+0x270);
    put(model,0x360,model+Asset);model[Asset]=16;put(model,Asset+8,123u);
    Tile old[24]{};old[3]={4,8,9,0,0};
    put(mgr,8,old);put(mgr,0x10,uint16_t(24));put(mgr,0x12,uint16_t(24));
    put(mgr,0x964,22u);put(mgr,0x840,141u);
    Byte* stock[141]{};
    for(int i=0;i<141;i++)stock[i]=i<22?model:model+i;
    memcpy(mgr+0x40,stock,sizeof stock);
    pool=new Byte[0x11000]{};
    assert(publish(mgr));assert(!publish(mgr));
    assert(get<u32>(mgr,0x840)==143&&get<u32>(mgr,0x964)==24);
    auto* list=(Byte**)(mgr+0x40);
    for(int i=0;i<141;i++)assert(stock[i]==list[i+(i>=22?2:0)]);
    auto tiles=get<Tile*>(mgr,8);
    assert(get<uint16_t>(mgr,0x10)==26&&!memcmp(tiles,old,sizeof old));
    for(int i=0;i<2;i++){
        auto& s=stations[i];auto& t=tiles[24+i];
        assert(s.object==list[22+i]&&t.station==s.id&&t.image==s.picture&&t.label==s.label);
        assert(lookup(nullptr,s.id,0x36)==s.object+Asset&&get<u32>(s.object,Asset+8)==s.id);
        assert(get<Byte*>(s.object,0)==s.object);
    }
    puts("OK registry 141->143, wheel 22->24, original slots retained, two cover keys");
    visible=false;delete[] pool;pool=nullptr;installed=nullptr;
}
static Track mock(string path){
    auto p=fs::u8path(path);
    Track t;
    assert(readTrack(p,t,int(distance(p.begin(),p.end()))-1));
    t.ms=1000;
    return t;
}
static void programTests(){
    auto solo=mock("Artist-Title_Song.mp3");
    assert(solo.title=="Artist-Title_Song"&&secondLine(solo).empty());
    auto one=mock("2-Band/Echoes.mp3");
    assert(one.artist=="Band"&&one.album.empty()&&one.title=="Echoes");
    auto two=mock("2-Band/03-Album/1-Café.mp3");
    assert(secondLine(two)=="Band - Album"&&two.order==1&&two.title=="Café");
    for(auto path:{"a-Talk.wav","A-Talk.wav","a6-Talk.wav","6a-Talk.wav","A6-Talk.wav","6A-Talk.wav"}){
        auto t=mock(path);
        assert(t.ad&&t.title=="Talk"&&secondLine(t)=="Advertisement");
        assert(t.order==(path[1]=='-'?INT_MAX:6));
    }
    assert(!mock("AB-Track.mp3").ad&&mock("9 Lives.mp3").order==INT_MAX);
    Station s;
    for(auto name:{"2-B/1-X/1-B1.mp3","1-A/2-Z/1-AZ1.mp3","1-A/1-X/2-AX2.mp3",
        "1-A/1-X/1-AX1.mp3","1-A/1-X/A3-Spot.mp3","1-A/1-X/End.mp3","C/Y/Free.mp3"})
        s.tracks.push_back(mock(name));
    Schedule sc;sc.init(s,9);
    assert(sc.at(s,0).index==3&&sc.queue==Indices({3,2,4,5,1,0,6}));
    assert(sc.at(s,1499).index==2&&sc.at(s,1499).offset==499);
    assert(sc.at(s,7000).index==3&&sc.at(s,7000).cycle==1);
    Station mixed;
    for(auto name:{"B/1-X/1-a.mp3","B/1-X/2-b.mp3","A/1-Z/1-a.mp3","A/1-Z/2-b.mp3"})
        mixed.tracks.push_back(mock(name));
    sc.init(mixed,51);unordered_set<size_t> starts;
    for(int i=0;i<50;++i){
        starts.insert(sc.at(mixed,i*4000).index);
        assert(sc.queue==Indices({0,1,2,3})||sc.queue==Indices({2,3,0,1}));
    }
    assert(starts.size()==2);
    Station slots;
    for(auto name:{"1-a.mp3","2-b.mp3","3-c.mp3","4-d.mp3","5-e.mp3","6A-ad.mp3",
                   "7-g.mp3","last.mp3","a-spot.mp3","tail.mp3"})slots.tracks.push_back(mock(name));
    for(bool random:{false,true}){
        slots.randomMode=random;
        sc.init(slots,15);
        unordered_set<size_t> places;
        for(int i=0;i<100;++i){
            sc.at(slots,sc.duration*i);
            const auto& q=sc.queue;
            assert(q[5]==5&&unordered_set<size_t>(q.begin(),q.end()).size()==10);
            places.insert(find(q.begin(),q.end(),8)-q.begin());
            if(!random){
                auto pos=[&](size_t x){return find(q.begin(),q.end(),x);};
                assert(pos(0)<pos(1)&&pos(6)<pos(7)&&pos(6)<pos(9));
            }
        }
        assert(places.size()>2);
    }
    mixed.randomMode=true;mixed.tracks.push_back(mock("A/1-Z/A2-spot.mp3"));
    sc.init(mixed,9);
    for(int i=0;i<50;++i){
        sc.at(mixed,i*sc.duration);
        Indices local;
        for(auto x:sc.queue)if(x>=2)local.push_back(x);
        assert(local.size()==3&&local[1]==4);
    }
    mixed.tracks.pop_back();sc.init(mixed,12);
    size_t last=SIZE_MAX;unordered_set<size_t> first;
    for(int i=0;i<100;++i){
        sc.at(mixed,i*sc.duration);
        assert(sc.queue.front()!=last&&unordered_set<size_t>(sc.queue.begin(),sc.queue.end()).size()==4);
        last=sc.queue.back();first.insert(sc.queue.front());
    }
    assert(first.size()>1);
    GameClock c;
    assert(c.sample(400,300)==0&&c.sample(900,800)==500);
    assert(c.sample(900,6000)==500&&!c.running(6000));
    assert(c.sample(1100,6200)==700&&c.running(6200));
    assert(c.sample(0,6300)==700);
    puts("OK folders, tags, ads, shuffling, order, pause and rollover");
}
static void makeWave(fs::path p){
    fs::create_directories(p.parent_path());
    ma_encoder enc{};auto cfg=ma_encoder_config_init(ma_encoding_format_wav,ma_format_s16,1,48000);
    assert(ma_encoder_init_file_w(p.c_str(),&cfg,&enc)==MA_SUCCESS);
    vector<ma_int16> pcm(2*48000);
    for(size_t i=0;i<pcm.size();++i)pcm[i]=(i%100<50?1:-1)*(i<48000?1000:12000);
    ma_uint64 written=0;
    assert(ma_encoder_write_pcm_frames(&enc,pcm.data(),pcm.size(),&written)==MA_SUCCESS);
    ma_encoder_uninit(&enc);
}
static float peak(Player& p,int steps=10){
    float result=0;
    for(int k=0;k<steps;++k){
        if(p.stream.active)p.stream.pump();
        float samples[960*2]{};ma_uint64 n=0;
        assert(ma_engine_read_pcm_frames(&p.engine,samples,960,&n)==MA_SUCCESS);
        for(float x:samples)result=max(result,abs(x));
        if(result>0.00001f)break;
        Sleep(1);
    }
    return result;
}
static void playerTest(){
    makeWave(root/"First"/"1-X.wav");
    makeWave(root/"First"/"2-Y.wav");
    makeWave(root/"Second"/"Z.wav");
    discover();
    assert(stations.size()==2&&!fmError);
    testReception();testWheel();
    {
        Player p;assert(p.init(true));p.index(40);
        assert(p.clocks[0].duration==4000);
        p.update(0,0);assert(p.slot.index==0&&peak(p)<0.06f);
        p.update(1,500);assert(p.current==1&&p.opened);
        p.update(-1,800);assert(!playing);
        p.update(0,1500);assert(p.slot.offset==1500&&peak(p)>0.06f);
        p.update(0,2111);assert(p.slot.index==1&&p.slot.offset==111);
        p.update(-1,2200);
        p.update(0,12890);assert(p.slot.index==0&&p.slot.offset==890&&p.slot.cycle==3);
        p.update(1,2500);assert(p.slot.cycle==1&&p.slot.offset==500);
    }
    auto file=root/"First"/"FM.ini";
    auto load=[&](){ifstream src(file,ios::binary);return string(istreambuf_iterator<char>(src),{});};
    auto raw=load();
    raw.replace(raw.find("\nMode=Auto"),10,"\nMode=Random");
    raw.replace(raw.find("Title=X"),7,"Title=Station = X");
    ofstream(file,ios::binary)<<raw;
    makeWave(root/"First"/"Band"/"Album"/"a-Jingle.wav");
    discover();assert(load().starts_with(raw)&&stations[0].randomMode&&stations[0].tracks.size()==3);
    assert(stations[0].tracks[0].title=="Station = X");
    auto saved=load();discover();assert(saved==load());
    auto legacy=root/"Second"/"FM.ini";
    ofstream(legacy,ios::binary)<<"[Radio]\nModo=Random\n[Faixa 1]\nArquivo=Z.wav\nTitulo=Legacy\nArtista=Band\nOrdem=6\n";
    makeWave(root/"Second"/"New.wav");
    discover();
    assert(stations[1].randomMode&&stations[1].tracks.size()==2);
    assert(stations[1].tracks[0].title=="Legacy"&&stations[1].tracks[0].order==6);
    ifstream in(legacy,ios::binary);
    string text(istreambuf_iterator<char>(in),{});
    assert(text.find("[Track 2]")!=string::npos&&text.find("File=New.wav")!=string::npos);
    puts("OK live tuning seeks to audible samples, loop, FM.ini changes and discovery");
}
static int libraryTest(){
    discover();Player p;assert(p.init(true));p.index(678);
    size_t count=0;
    for(int i=0;i<int(stations.size());++i){
        auto& s=stations[i];auto& clock=p.clocks[i];
        assert(clock.duration&&clock.valid.size()==s.tracks.size());
        clock.at(s,0);
        for(size_t k=0;k<clock.queue.size();++k){
            auto n=clock.queue[k];auto& t=s.tracks[n];
            p.update(i,(k?clock.ends[k-1]:0)+t.ms/2);
            if(!p.opened||p.slot.index!=n||peak(p,250)<=0.00001f){
                cerr<<"No audio: "<<utf(t.path.filename())<<endl;return 6;
            }
            ++count;p.update(-1,0);
        }
        cout<<s.name<<" | "<<s.tracks.size()<<" | "<<clock.duration<<" ms"<<endl;
    }
    cout<<"OK mid-track audio: "<<count<<endl;return count?0:3;
}
int wmain(int argc,wchar_t** argv){
    if(argc==3&&wstring(argv[1])==L"--check-copy"){
        root=argv[2];return libraryTest();
    }
    assert(argc==1);
    programTests();
    auto sandbox=fs::temp_directory_path()/("whytest-"+to_string(GetCurrentProcessId())+"-"+to_string(GetTickCount64()));
    assert(fs::create_directory(sandbox));
    root=sandbox/"radios";playerTest();
    for(auto& e:fs::recursive_directory_iterator(sandbox))
        if(e.is_regular_file())fs::remove(e.path());
    for(auto name:{"First/Band/Album","First/Band","First","Second"})fs::remove(root/name);
    fs::remove(root);fs::remove(sandbox);
    return 0;
}
