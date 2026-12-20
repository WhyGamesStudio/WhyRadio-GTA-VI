#pragma once
#include <windows.h>
#include <shlobj.h>
#include <vise_game.hpp>
#include <game_ui.hpp>
#include <MinHook.h>
#include <miniaudio.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <map>
#include <numeric>
#include <random>
#include <atomic>
#include <cstdarg>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>
namespace fs=std::filesystem;
using namespace std;
using vise::game::joaat32;
namespace N=vise::natives;
using u32=uint32_t;
using u64=uint64_t;
using Byte=unsigned char;
static fs::path root,cache;
static mutex fileLock;
string utf(const fs::path& p){
    auto x=p.u8string(); return {x.begin(),x.end()};
}
void note(const char* fmt,...){
    lock_guard guard(fileLock);
    FILE* out=_wfopen((root/L"WhyRadio.log").c_str(),L"ab");
    if(!out)return;
    SYSTEMTIME t;GetLocalTime(&t);
    fprintf(out,"%02d:%02d:%02d  ",t.wHour,t.wMinute,t.wSecond);
    va_list v;va_start(v,fmt);vfprintf(out,fmt,v);va_end(v);
    fputs("\r\n",out);fclose(out);
}
struct Track{
    int order;
    fs::path path;
    string artist,album,title;
    // Keep folder identities separate from editable on-screen labels.
    vector<wstring> folders;
    bool ad=false;
    u64 ms=0;
    u32 rate=0;
    bool media=false;
};
struct Station{
    string name,key;
    fs::path art;
    u32 id=0,label=0,texture=0;
    u64 picture=0;
    vector<Track> tracks;
    bool randomMode=false,playlist=false;
    Byte* object=nullptr;
};
constexpr size_t MaxStations=16;
static vector<Station> stations;
wstring lower(wstring x){
    CharLowerBuffW(x.data(),DWORD(x.size())); return x;
}
struct NameParts{
    string name;
    int order=INT_MAX;
    bool ad=false;
};
NameParts splitName(string text,bool audio){
    NameParts out{text};
    auto dash=text.find('-');
    if(!dash||dash==string::npos||dash+1==text.size())return out;
    auto prefix=text.substr(0,dash);
    auto isA=[](char ch){return ch=='A'||ch=='a';};
    if(audio&&(isA(prefix.front())||isA(prefix.back()))){
        if(isA(prefix.front()))prefix.erase(0,1);
        else prefix.pop_back();
        out.ad=true;
    }
    if(!prefix.empty()){
        int n=0;
        const char* end=prefix.data()+prefix.size();
        auto r=from_chars(prefix.data(),end,n);
        if(r.ec!=errc{}||r.ptr!=end||n<0||n==INT_MAX)return {text};
        out.order=n;
    }
    auto first=text.find_first_not_of(" \t",dash+1);
    if(first==string::npos)return {text};
    out.name=text.substr(first);
    return out;
}
bool readTrack(const fs::path& p,Track& t,int depth=0){
    auto ext=lower(p.extension().wstring());
    if(ext!=L".mp3"&&ext!=L".flac"&&ext!=L".wav"&&ext!=L".m4a")return false;
    auto part=splitName(utf(p.stem()),true);
    t={part.order,p,"","",part.name};
    t.ad=part.ad;
    auto dir=p.parent_path();
    for(int i=0;i<depth;++i){
        t.folders.insert(t.folders.begin(),dir.filename().wstring());
        dir=dir.parent_path();
    }
    if(depth)t.artist=splitName(utf(t.folders[0]),false).name;
    if(depth==2)t.album=splitName(utf(t.folders[1]),false).name;
    return !t.title.empty();
}
string secondLine(const Track& t){
    if(t.ad)return "Advertisement";
    if(t.artist.empty())return t.album;
    if(t.album.empty())return t.artist;
    auto text=t.artist+" - "+t.album;
    return text.size()<=255?text:t.artist;
}
void scan(Station& s,const fs::path& dir,int depth=0){
    for(auto& entry:fs::directory_iterator(dir,fs::directory_options::skip_permission_denied)){
        auto p=entry.path();
        if(GetFileAttributesW(p.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)continue;
        if(entry.is_directory()){if(depth<2)scan(s,p,depth+1);continue;}
        if(!entry.is_regular_file())continue;
        auto name=lower(p.filename().wstring());
        if(!depth&&(name==L"cover.png"||((name==L"capa.png"||name==L"cover.jpg"||name==L"cover.jpeg")&&s.art.empty())||((name==L"capa.jpg"||name==L"capa.jpeg"||name==L"logo.png")&&s.art.empty()))){s.art=p;continue;}
        Track t;
        if(readTrack(p,t,depth))s.tracks.push_back(move(t));
    }
}
#include "lists.hpp"
#include "fm.hpp"
void discover(){
    stations.clear();
    for(auto& dir:fs::directory_iterator(root)){
        if(!dir.is_directory()||(GetFileAttributesW(dir.path().c_str())&FILE_ATTRIBUTE_REPARSE_POINT))continue;
        Station s; s.name=utf(dir.path().filename());
        if(s.name.size()>255){note("Station name too long: %s",s.name.c_str());continue;}
        s.id=joaat32("whyradio/"+utf(lower(dir.path().filename().wstring())));
        s.key="whyradio_"+to_string(s.id);
        if(!s.id||any_of(stations.begin(),stations.end(),[&](auto& a){return a.id==s.id;})){note("Duplicate station ID: %s",s.name.c_str());continue;}
        try{
            scan(s,dir.path());
            syncFM(s,dir.path());
        }catch(...){fmError=true;note("Could not read station: %s",s.name.c_str());continue;}
        if(s.tracks.empty()){note("No tracks: %s",s.name.c_str());continue;}
        stations.push_back(move(s));
    }
    localLists();
    sort(stations.begin(),stations.end(),[](auto& a,auto& b){return a.name<b.name;});
    if(stations.size()>MaxStations){note("Station limit reached (%zu). Skipping additional stations.",MaxStations);stations.resize(MaxStations);}
    for(auto& s:stations)note("%s [%08X] %zu tracks | %s",s.name.c_str(),s.id,s.tracks.size(),s.playlist?"M3U":s.randomMode?"Random":"Auto");
}
int stationIndex(u32 id){
    for(int i=0;i<int(stations.size());++i)if(stations[i].id==id)return i;
    return -1;
}
static atomic<int> requested{-1};
static atomic<u64> heartbeat{0},playing{0};
static atomic<bool> done{false};
static float volume=0.38f;
#include "m4a.hpp"
#include "schedule.hpp"
#include "player.hpp"
