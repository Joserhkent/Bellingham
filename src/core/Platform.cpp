#include "Platform.h"

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

void grafik::setupConsole()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // tildes correctas en la consola
#endif
}

std::filesystem::path grafik::executableDir()
{
    namespace fs = std::filesystem;
    std::error_code ec;
#if defined(_WIN32)
    wchar_t buf[32768];
    const DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    return n ? fs::path(std::wstring(buf, n)).parent_path() : fs::path();
#elif defined(__APPLE__)
    char buf[4096];
    uint32_t n = sizeof(buf);
    return _NSGetExecutablePath(buf, &n) == 0 ? fs::weakly_canonical(buf, ec).parent_path() : fs::path();
#else
    return fs::read_symlink("/proc/self/exe", ec).parent_path();
#endif
}
