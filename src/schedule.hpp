#pragma once
// Grouping and clock maths are independent of the sound device.
static atomic<u64> broadcastMs{0};
struct GameClock {
    bool valid=false;
    u32 last=0;
    u64 elapsed=0,changed=0;
    u64 sample(u32 ticks,u64 now){
        if(!valid){valid=true;changed=now;last=ticks;}
        if(ticks!=last){
            const u32 dt=ticks-last; // unsigned arithmetic also handles wrap
            // Ignore jumps from loading a save or resetting the game timer.
            if(dt<=now-changed+2000)elapsed+=dt;
            last=ticks;changed=now;
        }
        return elapsed;
    }
    bool running(u64 now)const{return valid&&now-changed<200;}
};
using Indices=vector<size_t>;
struct Slot {
    int rank;
    bool ad;
    Indices songs;
};
// A folder is one unit in its parent. An unnumbered commercial can fill
// any unpinned slot, without moving a numbered commercial out of place.
static Indices autoOrder(const Station& s,const Indices& ids,size_t depth,mt19937& rng){
    map<wstring,Indices> children;
    vector<Slot> units;
    for(auto i:ids){
        const auto& t=s.tracks[i];
        if(depth<t.folders.size())children[t.folders[depth]].push_back(i);
        else units.push_back({t.order,t.ad,{i}});
    }
    for(auto& [dir,list]:children)
        units.push_back({splitName(utf(dir),false).order,false,autoOrder(s,list,depth+1,rng)});
    shuffle(units.begin(),units.end(),rng);
    stable_sort(units.begin(),units.end(),[](const Slot& a,const Slot& b){return a.rank<b.rank;});
    Indices free,regular,ads;
    bool hasNumbers=false;
    for(size_t i=0;i<units.size();++i){
        auto& u=units[i];
        if(!u.ad&&u.rank!=INT_MAX)hasNumbers=true;
        if(u.ad&&u.rank!=INT_MAX)continue;
        free.push_back(i);
        (u.ad?ads:regular).push_back(i);
    }
    // A6 among unnumbered items still means position six.
    if(!hasNumbers){
        for(size_t i=units.size();i-->0;){
            auto& u=units[i];
            if(u.ad&&u.rank!=INT_MAX){
                size_t dst=min<size_t>(max(1,u.rank)-1,units.size()-1);
                if(dst>i)rotate(units.begin()+i,units.begin()+i+1,units.begin()+dst+1);
            }
        }
        free.clear();regular.clear();ads.clear();
        for(size_t i=0;i<units.size();++i){
            if(units[i].ad&&units[i].rank!=INT_MAX)continue;
            free.push_back(i);(units[i].ad?ads:regular).push_back(i);
        }
    }
    Indices order(units.size());iota(order.begin(),order.end(),0);
    if(!ads.empty()){
        shuffle(free.begin(),free.end(),rng);
        for(size_t i=0;i<ads.size();++i)order[free[i]]=ads[i];
        sort(free.begin()+ads.size(),free.end());
        for(size_t i=0;i<regular.size();++i)order[free[ads.size()+i]]=regular[i];
    }
    Indices result;result.reserve(ids.size());
    for(auto k:order)result.insert(result.end(),units[k].songs.begin(),units[k].songs.end());
    return result;
}
static bool fixedAd(const Track& t){return t.ad&&t.order!=INT_MAX;}
// Random mixes different artists. Within each folder's subsequence, a
// numbered ad retains its local slot. A root ad counts the entire station.
static void placeAds(const Station& s,Indices& q,size_t depth){
    Indices ads,music;
    map<wstring,Indices> positions;
    for(size_t n=0;n<q.size();++n){
        const auto& t=s.tracks[q[n]];
        if(t.folders.size()==depth&&fixedAd(t))ads.push_back(q[n]);
        else music.push_back(q[n]);
    }
    if(!ads.empty()){
        stable_sort(ads.begin(),ads.end(),[&](size_t x,size_t y){return s.tracks[x].order<s.tracks[y].order;});
        size_t next=0,used=0;
        for(size_t i=0;i<q.size();++i){
            bool due=next<ads.size()&&(i+1>=size_t(s.tracks[ads[next]].order)||used==music.size());
            q[i]=due?ads[next++]:music[used++];
        }
    }
    for(size_t i=0;i<q.size();++i){
        auto& f=s.tracks[q[i]].folders;
        if(f.size()>depth)positions[f[depth]].push_back(i);
    }
    for(auto& [_,slots]:positions){
        Indices child;
        for(auto i:slots)child.push_back(q[i]);
        placeAds(s,child,depth+1);
        for(size_t j=0;j<slots.size();++j)q[slots[j]]=child[j];
    }
}

struct AirTime {
    size_t index=SIZE_MAX;
    u64 cycle=0,offset=0;
};
struct Schedule {
    Indices valid,queue;
    vector<u64> ends;
    u64 duration=0,cycle=UINT64_MAX;
    u32 seed=0;
    void init(const Station& s,u32 salt){
        *this=Schedule{};
        seed=s.id^salt;
        for(size_t i=0;i<s.tracks.size();++i){
            if(!s.tracks[i].ms)continue;
            valid.push_back(i);duration+=s.tracks[i].ms;
        }
    }
    Indices make(const Station& s,u64 round,size_t last)const{
        seed_seq seeds{seed,u32(round),u32(round>>32)};
        mt19937 rng(seeds);
        Indices ids=valid;
        if(s.playlist)return ids;
        if(!s.randomMode){
            auto ordered=autoOrder(s,ids,0,rng);
            // Retry ties without violating a fixed position or splitting a folder.
            for(int i=0;i<5&&ordered.size()>1&&ordered.front()==last;++i)
                ordered=autoOrder(s,ids,0,rng);
            return ordered;
        }
        shuffle(ids.begin(),ids.end(),rng);
        const bool pinned=any_of(ids.begin(),ids.end(),[&](auto i){return fixedAd(s.tracks[i]);});
        if(pinned)placeAds(s,ids,0);
        if(ids.size()>1&&ids.front()==last){
            if(!pinned)swap(ids.front(),ids[uniform_int_distribution<size_t>(1,ids.size()-1)(rng)]);
            else{
                // Only swap within a folder so other ads keep their ranks.
                auto& first=s.tracks[ids.front()];
                for(size_t j=1;j<ids.size()&&!fixedAd(first);++j){
                    auto& other=s.tracks[ids[j]];
                    if(!fixedAd(other)&&first.folders==other.folders){swap(ids.front(),ids[j]);break;}
                }
            }
        }
        return ids;
    }
    AirTime at(const Station& s,u64 now){
        if(!duration)return {};
        auto round=now/duration;
        if(round!=cycle){
            size_t last=queue.empty()?SIZE_MAX:queue.back();
            queue=make(s,round,last);
            cycle=round;ends.clear();u64 sum=0;
            for(auto i:queue){sum+=s.tracks[i].ms;ends.push_back(sum);}
        }
        u64 phase=now%duration;
        auto n=size_t(upper_bound(ends.begin(),ends.end(),phase)-ends.begin());
        return {queue[n],cycle,phase-(n?ends[n-1]:0)};
    }
};
