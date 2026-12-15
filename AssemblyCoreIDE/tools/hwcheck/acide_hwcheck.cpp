// acide_hwcheck: the command-line verification kit of the Edge auto-detection (P5). The program fills the environment; the commands are in
// hwcheck.cpp (hwcheckRun). Usage: acide_hwcheck --help.
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "hwcheck.h"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
// <csignal> cannot be included here: the services' include folder (a PUBLIC include directory of acide_services) has its own signal.h,
// which shadows the system's <signal.h>. The one POSIX function needed is declared by hand.
extern "C" {
typedef void (*AcideSigHandler)(int);
AcideSigHandler signal(int, AcideSigHandler);
}
#endif

namespace {

std::atomic<bool> g_stop{false};

#ifdef _WIN32
BOOL WINAPI onCtrl(DWORD type) {
    if (type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT) return FALSE;
    g_stop = true;                                         // watch stops at its next turn and still writes --out
    return TRUE;
}
#else
void onSignal(int) { g_stop = true; }
const int kSigInt = 2;                                     // SIGINT on every POSIX system this builds on
#endif

std::string exeDir(const char* argv0) {
    std::error_code ec;
    std::filesystem::path p;
#ifdef _WIN32
    wchar_t buf[4096];
    const DWORD n = GetModuleFileNameW(nullptr, buf, 4096);
    if (n > 0 && n < 4096) p = std::filesystem::path(std::wstring(buf, n));
#else
    p = std::filesystem::read_symlink("/proc/self/exe", ec);
#endif
    if (p.empty() && argv0) p = std::filesystem::absolute(argv0, ec);
    return p.empty() ? std::string() : p.parent_path().generic_u8string();
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleCtrlHandler(onCtrl, TRUE);
#else
    signal(kSigInt, onSignal);
#endif
    std::vector<std::string> args(argv + 1, argv + argc);
    acide::hwcheck::Env env;
    std::error_code ec;
    env.cwd = std::filesystem::current_path(ec).generic_u8string();
#ifdef _WIN32
    {   // (_dupenv_s: MSVC deprecates getenv)
        char* h = nullptr;
        size_t n = 0;
        if (_dupenv_s(&h, &n, "ACIDE_HOME") == 0 && h) env.acideHome = h;
        std::free(h);
    }
#else
    if (const char* h = std::getenv("ACIDE_HOME")) env.acideHome = h;
#endif
    env.exeDir = exeDir(argc > 0 ? argv[0] : nullptr);
    env.stopRequested = [] { return g_stop.load(); };
    return acide::hwcheck::hwcheckRun(args, std::cout, std::cerr, env);
}
