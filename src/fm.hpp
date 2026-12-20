#pragma once
#include <charconv>
#include <random>
#include <unordered_map>
#include <unordered_set>

static bool byOrder(const Track& a,const Track& b){
    return a.order!=b.order?a.order<b.order:a.path<b.path;
}
static string cleanFM(const string& text){
    auto start=text.find_first_not_of(" \t\r\n");
    if(start==string::npos)return {};
    return text.substr(start,text.find_last_not_of(" \t\r\n")-start+1);
}
static string asciiLower(string text){
    for(char& c:text)if(c>='A'&&c<='Z')c+=32;
    return text;
}
static int numberFM(const string& value){
    int n=0;
    const auto end=value.data()+value.size();
    auto result=from_chars(value.data(),end,n);
    return result.ec==errc{}&&result.ptr==end&&n>=0&&n<INT_MAX?n:-1;
}
struct FMEntry{
    string path,title,artist,album,order;
};
struct FMFile{
    HANDLE h=INVALID_HANDLE_VALUE;
    ~FMFile(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
static bool fmError=false;
static const char* guideFM=
    "; WhyRadio 0.4 | Stations keep playing while you tune away.\r\n"
    "; Mode=Auto    Play numbered items first in each folder. Shuffle the rest.\r\n"
    "; Mode=Random  Shuffle the whole station once per cycle. Numbered ads keep their local slots.\r\n"
    "; Try Song.mp3, Artist\\Song.mp3 or 1-Artist\\2-Album\\3-Song.mp3.\r\n"
    "; A-Spot.mp3 plays once at random. A6-Spot.mp3 and 6A-Spot.mp3 use local slot 6.\r\n"
    "; Edit Title, Artist, Album or Order. Order=auto reads the number in the filename.\r\n"
    "; File is relative to this station. The number in [Track N] only identifies the entry.\r\n"
    "; Save as UTF-8 and restart the game. New tracks are added automatically.\r\n";
static bool syncFM(Station& s,const fs::path& dir){
    sort(s.tracks.begin(),s.tracks.end(),byOrder);
    auto file=dir/L"FM.ini";
    auto problem=[&](const char* msg){
        note("%s / FM.ini: %s",s.name.c_str(),msg);
        fmError=true;return false;
    };
    FMFile f;
    f.h=CreateFileW(file.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,
                    FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    bool write=f.h!=INVALID_HANDLE_VALUE;
    if(!write)f.h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    BY_HANDLE_FILE_INFORMATION info{};
    if(f.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(f.h,&info)||
       (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||info.nNumberOfLinks>1)
        return problem("unable to open local file");
    if(info.nFileSizeHigh||info.nFileSizeLow>32*1024*1024)return problem("file too large");
    string raw(info.nFileSizeLow,0);
    DWORD count=0;
    if(!raw.empty()&&(!ReadFile(f.h,raw.data(),DWORD(raw.size()),&count,nullptr)||count!=raw.size()||
        raw.find('\0')!=string::npos||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),nullptr,0)))
        return problem("read or encoding error, save as UTF-8");
    unordered_map<wstring,FMEntry> entries;
    unordered_set<string> sections;
    FMEntry row;
    bool inTrack=false,radio=false,hasMode=false;
    auto finish=[&]{
        if(!row.path.empty()){
            replace(row.path.begin(),row.path.end(),'/','\\');
            entries[lower(fs::u8path(row.path).wstring())]=move(row);
        }
        row={};
    };
    size_t start=raw.starts_with("\xEF\xBB\xBF")?3:0;
    while(start<raw.size()){
        auto end=raw.find('\n',start);
        string line=cleanFM(raw.substr(start,end-start));
        start=end==string::npos?raw.size():end+1;
        if(line.empty()||line[0]==';'||line[0]=='#')continue;
        if(line[0]=='['&&line.back()==']'){
            finish();
            string section=asciiLower(cleanFM(line.substr(1,line.size()-2)));
            // Keep pre-0.4 station files readable, including their existing track IDs.
            if(section.starts_with("faixa "))section.replace(0,6,"track ");
            sections.insert(section);
            inTrack=section.starts_with("track ");
            radio=section=="radio";
            continue;
        }
        auto eq=line.find('=');
        if(eq==string::npos)continue;
        string key=asciiLower(cleanFM(line.substr(0,eq))),v=cleanFM(line.substr(eq+1));
        if(radio&&(key=="mode"||key=="modo")){
            hasMode=true;v=asciiLower(v);
            s.randomMode=v=="random"||v=="aleatorio"||v=="shuffle"||v=="aleatório";
        }
        if(!inTrack)continue;
        if((key=="file"||key=="arquivo"))row.path=v;
        if((key=="order"||key=="ordem"))row.order=v;
        if((key=="title"||key=="titulo"))row.title=v;
        if((key=="artist"||key=="artista"))row.artist=v;
        if(key=="album")row.album=v;
    }
    finish();
    string add;
    if(!hasMode){
        if(raw.empty())add="\xEF\xBB\xBF";
        add+=guideFM;
        add+="[Radio]\r\nMode=Auto\r\n";
    }
    size_t id=0;
    for(auto& t:s.tracks){
        const auto rel=t.path.lexically_relative(dir);
        auto found=entries.find(lower(rel.wstring()));
        if(found!=entries.end()){
            auto& e=found->second;
            int order=numberFM(e.order);
            if(order>=0)t.order=order;
            if(!e.title.empty()&&e.title.size()<=255)t.title=e.title;
            if(!e.artist.empty()&&e.artist.size()<=255)t.artist=e.artist;
            if(!e.album.empty())t.album=e.album;
            continue;
        }
        do{++id;}while(sections.contains("track "+to_string(id)));
        add+="\r\n[Track "+to_string(id)+"]\r\nFile="+utf(rel)+"\r\nOrder="+
             (t.order==INT_MAX?"auto":to_string(t.order))+"\r\nTitle="+t.title+
             "\r\nArtist="+t.artist+"\r\nAlbum="+t.album+"\r\n";
    }
    sort(s.tracks.begin(),s.tracks.end(),byOrder);

    if(add.empty())return true;
    if(!raw.empty()&&raw.back()!='\n')add.insert(0,"\r\n");
    if(!write||add.size()>MAXDWORD)return problem("unable to append tracks, check file permissions");
    if(!WriteFile(f.h,add.data(),DWORD(add.size()),&count,nullptr)||count!=add.size()){
        LARGE_INTEGER oldSize{};oldSize.QuadPart=raw.size();
        if(SetFilePointerEx(f.h,oldSize,nullptr,FILE_BEGIN))SetEndOfFile(f.h);
        return problem("failed to append tracks");
    }
    return true;
}
