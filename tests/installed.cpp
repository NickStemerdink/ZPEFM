// Run in a disposable directory beside one player ASI and the verified ViceHook.dll.
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <string>
#include <vector>
#include "../src/version.h"

namespace {
std::wstring pathOf(HMODULE module) {
    wchar_t path[32768];
    const DWORD n=GetModuleFileNameW(module,path,32768);
    return n && n<32768 ? std::wstring(path,n) : std::wstring{};
}

bool versionMatches(const wchar_t* path) {
    DWORD unused=0;
    const auto size=GetFileVersionInfoSizeW(path,&unused);
    std::vector<BYTE> info(size);
    if (!size || !GetFileVersionInfoW(path,0,size,info.data())) return false;
    void* data=nullptr;
    UINT length=0;
    if (!VerQueryValueW(info.data(),L"\\",&data,&length) || length<sizeof(VS_FIXEDFILEINFO)) return false;
    const auto& fixed=*static_cast<const VS_FIXEDFILEINFO*>(data);
    constexpr DWORD version[4]={ZPEFM_VERSION_NUMBERS};
    if (fixed.dwSignature!=VS_FFI_SIGNATURE ||
        fixed.dwFileVersionMS!=((version[0]<<16)|version[1]) ||
        fixed.dwFileVersionLS!=((version[2]<<16)|version[3])) return false;
    if (!VerQueryValueW(info.data(),L"\\VarFileInfo\\Translation",&data,&length) || length<4) return false;
    const auto* language=static_cast<const WORD*>(data);
    wchar_t key[80];
    for (const auto* field : {L"InternalName",L"ProductName"}) {
        std::swprintf(key,80,L"\\StringFileInfo\\%04x%04x\\%ls",unsigned(language[0]),
                      unsigned(language[1]),field);
        if (VerQueryValueW(info.data(),key,&data,&length) && length>=6 &&
            std::wcscmp(static_cast<const wchar_t*>(data),L"ZPEFM")==0) return true;
    }
    return false;
}

bool checkCue(HMODULE plugin,const wchar_t* name) {
    const auto resource=FindResourceW(plugin,name,L"WAVE");
    if (!resource) return false;
    const auto size=SizeofResource(plugin,resource);
    const auto loaded=LoadResource(plugin,resource);
    const auto* bytes=loaded ? static_cast<const BYTE*>(LockResource(loaded)) : nullptr;
    if (!bytes || size<=44 || size%2) return false;
    // The local renderer emits a canonical 44-byte PCM header, with no metadata.
    auto word=[&](size_t i) { return unsigned(bytes[i]) | (unsigned(bytes[i+1])<<8); };
    auto dword=[&](size_t i) { return word(i) | (word(i+2)<<16); };
    if (std::memcmp(bytes,"RIFF",4) || dword(4)!=size-8 || std::memcmp(bytes+8,"WAVEfmt ",8) ||
        dword(16)!=16 || word(20)!=1 || word(22)!=1 || dword(24)!=48000 || dword(28)!=96000 ||
        word(32)!=2 || word(34)!=16 || std::memcmp(bytes+36,"data",4) || dword(40)!=size-44) return false;
    for (DWORD i=44;i<size;++i) {
        if (bytes[i]) {
            std::printf("%ls: %lu PCM samples, 48 kHz mono, 16 bits\n",name,(size-44)/2);
            return true;
        }
    }
    return false;
}
}

int main(int argc,char** argv) {
    if (argc!=1 && (argc!=2 || std::strcmp(argv[1],"--combined"))) return 2;
    const bool combined=argc==2;
    const auto host=pathOf(nullptr);
    const auto slash=host.find_last_of(L"\\/");
    if (slash==std::wstring::npos || GetModuleHandleW(L"ViceHook.dll") ||
        GetModuleHandleW(L"ZPEFM.asi") || GetModuleHandleW(L"MAD.asi")) {
        std::fputs("Expected a clean test host.\n",stderr);
        return 1;
    }
    const auto folder=host.substr(0,slash+1);
    const auto path=folder+L"ZPEFM.asi";
    // Exercise the real loader, including import resolution and DLL_PROCESS_ATTACH.
    // Leave the modules loaded until process exit. ViceHook waits for a game image
    // on a worker thread and cannot safely be unloaded while that thread is running.
    const auto plugin=LoadLibraryW(path.c_str());
    if (!plugin) {
        std::fprintf(stderr,"LoadLibraryW failed for ZPEFM.asi (error %lu).\n",GetLastError());
        return 1;
    }
    if (plugin!=GetModuleHandleW(L"ZPEFM.asi") || _wcsicmp(pathOf(plugin).c_str(),path.c_str())) {
        std::fputs("Expected the adjacent ZPEFM.asi.\n",stderr);
        return 1;
    }
    if (combined && (GetModuleHandleW(L"MAD.asi") || GetProcAddress(plugin,"MadFrameV1") ||
                     GetFileAttributesW((folder+L"MAD.asi").c_str())!=INVALID_FILE_ATTRIBUTES)) {
        std::fputs("Combined ZPEFM must run without a separate MAD module or MadFrameV1 export.\n",stderr);
        return 1;
    }
    const auto hook=GetModuleHandleW(L"ViceHook.dll");
    if (!hook || _wcsicmp(pathOf(hook).c_str(),(folder+L"ViceHook.dll").c_str()) ||
        !GetProcAddress(hook,"scriptRegister") || !GetProcAddress(hook,"scriptUnregister") ||
        !GetProcAddress(hook,"keyboardHandlerRegister") || !GetProcAddress(hook,"keyboardHandlerUnregister") ||
        !GetProcAddress(hook,"unloadHandlerRegister") ||
        !GetProcAddress(hook,"worldGetAll") || !GetProcAddress(hook,"presentRegister") || !GetProcAddress(hook,"createTextureFromPixels")) {
        std::fputs("ZPEFM did not resolve the adjacent ViceHook.dll and its registration API.\n",stderr);
        return 1;
    }
    const auto symbol=GetProcAddress(hook,"getHookVersion");
    std::uint32_t (*hookVersion)()=nullptr;
    static_assert(sizeof(hookVersion)==sizeof(symbol));
    std::memcpy(&hookVersion,&symbol,sizeof(symbol));
    if (!hookVersion || hookVersion()!=0x000F00) {
        std::fputs("Expected ViceHook 0.15.0.\n",stderr);
        return 1;
    }
    if (!versionMatches(path.c_str())) {
        std::fputs("Expected ZPEFM " ZPEFM_VERSION " in the installed plugin's VERSIONINFO.\n",stderr);
        return 1;
    }
    const auto checkSounds=[&](std::initializer_list<const wchar_t*> names) {
        for (const auto* name : names) {
            if (!checkCue(plugin,name)) {
                std::fprintf(stderr,"Missing or invalid embedded WAVE resource %ls.\n",name);
                return false;
            }
        }
        return true;
    };
    if (!checkSounds({L"GRAB",L"DROP",L"LAUNCH",L"CHARGE",L"PULSE",L"MODE_UP",L"MODE_DOWN"})) return 1;
    if (combined) {
        if (!checkSounds({L"PIN",L"LINK",L"CUT",L"TWANG",L"TWANG_HARD"})) return 1;
        std::puts("ZPEFM with Pulse and MAD loaded as one ASI with ViceHook 0.15.0 and twelve embedded sounds.");
    } else std::puts("ZPEFM " ZPEFM_VERSION " loaded with ViceHook 0.15.0 and seven embedded sounds.");
    return 0;
}
