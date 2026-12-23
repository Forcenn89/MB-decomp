#pragma once

#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#include <cstring>

namespace magebros::vulkan::runtime_diagnostics {
inline HANDLE file=INVALID_HANDLE_VALUE;
inline const char* phase="startup";
inline void Write(const char* text) noexcept {
    if(file==INVALID_HANDLE_VALUE)return;
    DWORD written=0;
    const auto length=static_cast<DWORD>(std::strlen(text));
    (void)WriteFile(file,text,length,&written,nullptr);
    (void)FlushFileBuffers(file);
}
inline void Mark(const char* name) noexcept {
    phase=name;char line[256]{};
    std::snprintf(line,sizeof(line),"%lu ms %s\r\n",static_cast<unsigned long>(GetTickCount()),name);Write(line);
}
template<class Status>
inline void HeroStatus(const Status& hero) noexcept {
    char line[192]{};
    std::snprintf(line,sizeof(line),"hero: life %d; MP %d; magic %d; wand %d; gold %d\r\n",
        static_cast<int>(hero.life),static_cast<int>(hero.magicPoint),static_cast<int>(hero.magicLevel),
        static_cast<int>(hero.wandType),static_cast<int>(hero.gold));
    Write(line);
}
inline LONG WINAPI OnException(EXCEPTION_POINTERS* exception) noexcept {
    char line[384]{};
    if(exception&&exception->ExceptionRecord){
        const auto* record=exception->ExceptionRecord;
        // Log the offset from the module base as well: it stays stable between
        // ASLR runs, so a crash can be mapped back to the rebuilt executable.
        const char* address=static_cast<const char*>(record->ExceptionAddress);
        const HMODULE module=GetModuleHandleA(nullptr);
        const char* base=reinterpret_cast<const char*>(module);
        if(base&&address>=base)
            std::snprintf(line,sizeof(line),"native exception 0x%08lX at +%#lx; last phase: %s\r\n",
                static_cast<unsigned long>(record->ExceptionCode),
                static_cast<unsigned long>(address-base),phase);
        else
            std::snprintf(line,sizeof(line),"native exception 0x%08lX at %p; last phase: %s\r\n",
                static_cast<unsigned long>(record->ExceptionCode),record->ExceptionAddress,phase);
    }
    else std::snprintf(line,sizeof(line),"native exception; last phase: %s\r\n",phase);
    Write(line);return EXCEPTION_CONTINUE_SEARCH;
}
class Session {
public:
    Session() noexcept {
        char path[MAX_PATH+40]{};
        const DWORD size=GetTempPathA(MAX_PATH,path);
        if(size&&size<MAX_PATH){
            std::snprintf(path+size,sizeof(path)-size,"MageBros_Vulkan_runtime.log");
            file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        }
        previous_=SetUnhandledExceptionFilter(OnException);
        Write("MageBros Vulkan patch 147 - single executable\r\n");Mark("application.begin");
    }
    ~Session(){
        SetUnhandledExceptionFilter(previous_);
        if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
        file=INVALID_HANDLE_VALUE;
    }
private:
    LPTOP_LEVEL_EXCEPTION_FILTER previous_=nullptr;
};
} // namespace magebros::vulkan::runtime_diagnostics
#else
#include <cstdio>
#include <chrono>
namespace magebros::vulkan::runtime_diagnostics {
inline std::FILE* file=nullptr;
inline void Write(const char* text) noexcept {if(file){std::fputs(text,file);std::fflush(file);}std::fputs(text,stderr);}
inline void Mark(const char* name) noexcept {
    char line[256]{};
    const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    std::snprintf(line,sizeof(line),"%lld ms %s\n",static_cast<long long>(ms),name);Write(line);
}
template<class Status> inline void HeroStatus(const Status& hero) noexcept {
    char line[192]{};
    std::snprintf(line,sizeof(line),"hero: life %d; MP %d; magic %d; wand %d; gold %d\n",
                  int(hero.life),int(hero.magicPoint),int(hero.magicLevel),int(hero.wandType),int(hero.gold));
    Write(line);
}
class Session {
public:
    Session() noexcept {file=std::fopen("MageBros_Linux_runtime.log","w");Write("MageBros Vulkan Linux patch 148\n");Mark("application.begin");}
    ~Session(){if(file)std::fclose(file);file=nullptr;}
};
}
#endif
