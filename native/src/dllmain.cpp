// version.dll proxy: forwards the real exports to the system DLL, then installs the coop hooks.
#include <windows.h>

#include "MinHook.h"
#include "crash.h"
#include "intro.h"
#include "log.h"
#include "yyc.h"
#include "couch_compat.h"

#define PROXY_EXPORTS(X)            \
    X(GetFileVersionInfoA)          \
    X(GetFileVersionInfoByHandle)   \
    X(GetFileVersionInfoExA)        \
    X(GetFileVersionInfoExW)        \
    X(GetFileVersionInfoSizeA)      \
    X(GetFileVersionInfoSizeExA)    \
    X(GetFileVersionInfoSizeExW)    \
    X(GetFileVersionInfoSizeW)      \
    X(GetFileVersionInfoW)          \
    X(VerFindFileA)                 \
    X(VerFindFileW)                 \
    X(VerInstallFileA)              \
    X(VerInstallFileW)              \
    X(VerLanguageNameA)             \
    X(VerLanguageNameW)             \
    X(VerQueryValueA)               \
    X(VerQueryValueW)

#define DECLARE_REAL(name) static FARPROC g_real_##name = nullptr;
PROXY_EXPORTS(DECLARE_REAL)

// Stubs jump straight to the real function so arguments and return values pass through untouched.
#define DEFINE_STUB(name) \
    extern "C" __declspec(naked) void Proxy_##name() { __asm { jmp dword ptr [g_real_##name] } }
PROXY_EXPORTS(DEFINE_STUB)

namespace coop {bool InstallLocal();}
namespace {

HMODULE g_realVersion = nullptr;

bool LoadRealVersion() {
    wchar_t path[MAX_PATH] = {};
    const UINT len = GetSystemDirectoryW(path, MAX_PATH);  // SysWOW64 for this 32-bit process
    if (len == 0 || len + 13 >= MAX_PATH) return false;
    wcscat_s(path, L"\\version.dll");
    g_realVersion = LoadLibraryW(path);
    if (g_realVersion == nullptr) return false;
#define RESOLVE(name) g_real_##name = GetProcAddress(g_realVersion, #name);
    PROXY_EXPORTS(RESOLVE)
    return true;
}

// Runs on a worker thread: MinHook suspends threads and allocates, which must not happen under the loader lock.
DWORD WINAPI InstallCoop(LPVOID) {
    coop::LogOpen();
#ifdef COOP_VERSION
    coop::Log("couch: build %s", COOP_VERSION);
#endif
    yyc::InitImageDelta();
    coop::Log("coop_native loaded, image delta 0x%08X", static_cast<unsigned>(yyc::g_imageDelta));
    if (!yyc::IsSupportedBuild()) {
        coop::Log("unsupported Forager.exe build (expected PE timestamp 0x%08X); hooks not installed",
                  yyc::kExpectedTimestamp);
        return 0;
    }
    #if defined(COUCH_INPUT_TEST) && !defined(COUCH_LOG_ONLY)
    coop::CrashLoggerInstall();
    #endif
    if(!coop::compat::OriginalFiles()) {
        coop::Log("couch: unexpected game files or Steam update, co-op inactive");
        return 0;
    }
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK) {
        coop::Log("MH_Initialize failed: %s", MH_StatusToString(status));
        return 0;
    }
    if (!coop::InstallLocal()) {
        coop::Log("local hooks incomplete, disabled");
        return 0;
    }
    // Optional on the verified build. A failed shortcut leaves normal startup available.
    if(!coop::IntroInstall()) coop::Log("intro: some startup shortcuts unavailable");
    const MH_STATUS enabled = MH_EnableHook(MH_ALL_HOOKS);
    coop::Log("couch hooks %s", MH_StatusToString(enabled));
    return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        if (!LoadRealVersion()) return FALSE;
        const HANDLE thread = CreateThread(nullptr, 0, InstallCoop, nullptr, 0, nullptr);
        if (thread != nullptr) CloseHandle(thread);
    } else if (reason == DLL_PROCESS_DETACH && reserved == nullptr) {
        // Only on FreeLibrary; at process exit other threads are gone and unhooking is pointless.
        MH_Uninitialize();
        coop::LogClose();
    }
    return TRUE;
}
