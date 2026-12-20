#ifdef NDEBUG
#undef NDEBUG
#endif
// Build as 3 targets. Side-effect free host test, no game image or actual hook.
#include <windows.h>
#include <cassert>
using Main=void(*)();
static Main callback;
#ifdef FAKE_VICE
extern "C" __declspec(dllexport) void scriptRegister(HMODULE,Main fn){callback=fn;}
extern "C" __declspec(dllexport) void scriptUnregister(HMODULE){callback=nullptr;}
extern "C" __declspec(dllexport) void scriptWait(DWORD){ExitThread(0);}
extern "C" __declspec(dllexport) DWORD WINAPI testRun(void*){assert(callback);callback();return 5;}
#elif defined(FAKE_VISE)
#include <filesystem>
extern "C" __declspec(dllexport) int vise_core_bootstrap(const wchar_t* p){
    namespace fs=std::filesystem;
    auto root=fs::path(p);
    assert(root.filename()==L"WhyRadioHost");
    for(auto rel:{L"plugins/WhyRadio.asi",L"profiles/1.0.2.1.json",L"profiles/natives.1.0.2.1.json",L"vise.ini",L"scripts"})
        assert(fs::exists(root/rel));
    return 1;
}
#else
#include <cstdio>
int main(){
    auto mod=LoadLibraryW(L"ViceHook.dll"); assert(mod);
    for(int i=0;i<2;i++){
        auto host=LoadLibraryW(L"mods\\WhyRadioHost.asi"); assert(host);
        auto fn=GetProcAddress(mod,"testRun");assert(fn);
        auto h=CreateThread(nullptr,0,(LPTHREAD_START_ROUTINE)fn,nullptr,0,nullptr);assert(h);
        assert(WaitForSingleObject(h,5000)==WAIT_OBJECT_0);
        DWORD rc=5;assert(GetExitCodeThread(h,&rc)&&rc==0);
        CloseHandle(h);assert(GetModuleHandleW(L"vise_core.dll"));FreeLibrary(host);
    }
    puts("OK ViceHook dispatch, VISE bootstrap path, reload without duplicate host");
}
#endif
