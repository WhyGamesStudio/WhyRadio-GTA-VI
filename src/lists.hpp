#pragma once
// Local UTF-8 playlists. Only explicit paths to local audio are accepted.
static string trimList(string text){
    if(text.starts_with("\xEF\xBB\xBF"))text.erase(0,3);
    auto i=text.find_first_not_of(" \r\n\t\"");
    return i==string::npos?"":text.substr(i,text.find_last_not_of(" \r\n\t\"")-i+1);
}
static fs::path localFile(const fs::path& dir,const string& text){
    if(text.empty()||text.find("://")!=string::npos||text.starts_with("\\\\")||text.starts_with("//"))return {};
    fs::path f=fs::u8path(text);
    if(!f.is_absolute())f=dir/f;
    auto drive=GetDriveTypeW(f.root_path().c_str());
    if(drive!=DRIVE_FIXED&&drive!=DRIVE_REMOVABLE)return {};
    error_code ec;
    if(!fs::is_regular_file(f,ec)||ec)return {};
    return f.lexically_normal();
}
static void localLists(){
    ifstream ini(root/L"WhyRadio.ini",ios::binary);
    bool active=false;string raw;
    while(getline(ini,raw)){
        auto line=trimList(raw);
        if(line.empty()||line[0]==';'||line[0]=='#')continue;
        if(line[0]=='['){active=_stricmp(line.c_str(),"[Playlists]")==0;continue;}
        if(!active)continue;
        auto eq=line.find('=');
        if(eq==string::npos)continue;
        try{
            Station s;s.playlist=true;s.name=trimList(line.substr(0,eq));
            if(s.name.empty()||s.name.size()>255||s.name=="."||s.name==".."||s.name.find_first_of("\\/:*?\"<>|")!=string::npos)continue;
            auto name=fs::u8path(s.name);
            s.id=joaat32("whyradio/"+utf(lower(name.wstring())));
            s.key="whyradio_"+to_string(s.id);
            if(!s.id||any_of(stations.begin(),stations.end(),[&](auto& x){return x.id==s.id;})){
                note("Playlist skipped, station already exists: %s",s.name.c_str());continue;
            }
            auto file=localFile(root,trimList(line.substr(eq+1)));
            auto ext=lower(file.extension().wstring());
            if(ext!=L".m3u8"&&ext!=L".m3u"){note("Local playlist missing: %s",s.name.c_str());continue;}
            ifstream playlist(file,ios::binary);
            string row;
            while(getline(playlist,row)){
                string ref=trimList(row);
                if(ref.empty()||ref[0]=='#')continue;
                try{
                    auto audio=localFile(file.parent_path(),ref);
                    Track t;
                    if(!audio.empty()&&readTrack(audio,t,2)){
                        t.order=int(s.tracks.size()+1);
                        s.tracks.push_back(move(t));
                    }else note("Skipping playlist entry in %s",s.name.c_str());
                }catch(...){note("Invalid path in %s",s.name.c_str());}
            }
            if(s.tracks.empty()){note("Playlist has no local tracks: %s",s.name.c_str());continue;}
            for(auto ext:{L".png",L".jpg",L".jpeg"}){
                auto side=file;side.replace_extension(ext);
                auto art=root/name/(wstring(L"cover")+ext);
                if(!fs::is_regular_file(art))art=root/name/(wstring(L"capa")+ext);
                if(fs::is_regular_file(art)){s.art=art;break;}
                if(fs::is_regular_file(side)){s.art=side;break;}
            }
            stations.push_back(move(s));
        }catch(...){note("Failed to read local playlist");}
    }
}
