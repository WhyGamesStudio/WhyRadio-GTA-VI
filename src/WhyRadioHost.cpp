// ViceHook entry. Ask the installed VISE runtime to load only WhyRadio.
// VISE starts its own worker. Keep VISE active across ViceHook plugin reloads.
#include <windows.h>
#include <filesystem>
#include <cstdio>
namespace fs=std::filesystem;
static void (*waitFrame)(DWORD);
static void (*unreg)(HMODULE);
static void start(){
    wchar_t exe[4096]{};
    if(!GetModuleFileNameW(nullptr,exe,4096))return;
    auto runner=fs::path(exe).parent_path();
    auto home=runner/L"WhyRadioHost";
    auto report=[&](const char* line){
        if(auto f=_wfopen((home/L"host.log").c_str(),L"ab")){
            fprintf(f,"%lu %s\r\n",GetCurrentProcessId(),line);fclose(f);
        }
    };
    if(GetModuleHandleW(L"vise_core.dll")){report("VISE already running; no duplicate start.");return;}
    if(!fs::exists(home/L"plugins"/L"WhyRadio.asi")||!fs::exists(home/L"vise.ini")){report("Missing WhyRadio files.");return;}
    if(fs::exists(runner/L"plugins"/L"gta6-custom-radio.asi")){report("Another custom radio plugin is installed.");return;}
    // Use only the installed VISE build profiles. No game data in the ZIP.
    fs::create_directories(home/L"profiles");
    fs::create_directories(home/L"scripts");
    for(auto name:{L"1.0.2.1.json",L"natives.1.0.2.1.json"}){
        auto from=runner/L"profiles"/name, to=home/L"profiles"/name;
        if(!fs::is_regular_file(from)){report("Missing VISE profile 1.0.2.1.");return;}
        fs::copy_file(from,to,fs::copy_options::update_existing);
    }
    auto core=LoadLibraryW((runner/L"vise_core.dll").c_str());
    if(!core){report("Cannot load installed vise_core.dll.");return;}
    auto boot=(int(__cdecl*)(const wchar_t*))GetProcAddress(core,"vise_core_bootstrap");
    if(!boot||!boot(home.c_str())){report("VISE bootstrap failed.");FreeLibrary(core);return;}
    report("WhyRadio requested via ViceHook. Check WhyRadioHost/vise.log.");
}
static void run(){
    try{start();}catch(...){}
    for(;;)waitFrame(30000);
}
BOOL WINAPI DllMain(HMODULE self,DWORD why,LPVOID reserved){
    if(why==DLL_PROCESS_ATTACH){
        DisableThreadLibraryCalls(self);
        auto vh=GetModuleHandleW(L"ViceHook.dll");
        if(!vh)return FALSE;
        auto reg=(void(*)(HMODULE,void(*)()))GetProcAddress(vh,"scriptRegister");
        unreg=(void(*)(HMODULE))GetProcAddress(vh,"scriptUnregister");
        waitFrame=(void(*)(DWORD))GetProcAddress(vh,"scriptWait");
        if(!reg||!unreg||!waitFrame)return FALSE;
        reg(self,run);
    }else if(why==DLL_PROCESS_DETACH&&!reserved&&unreg)unreg(self);
    return TRUE;
}
