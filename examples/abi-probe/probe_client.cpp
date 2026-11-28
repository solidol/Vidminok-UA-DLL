#include <g_case/api.h>

#include <windows.h>
#include <cstdio>

int wmain(int argc, wchar_t **argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: g_case_probe_client <absolute DLL path>\n");
        return 2;
    }

    // Resolve the version export from the DLL provided by the caller.
    // Отримуємо експорт версії з DLL, яку вказав клієнт.
    HMODULE module = LoadLibraryW(argv[1]);
    if (!module) {
        std::fprintf(stderr, "LoadLibraryW failed: %lu\n", GetLastError());
        return 1;
    }
    FARPROC address = GetProcAddress(module, "GCaseGetAbiVersion");
    if (!address) {
        std::fprintf(stderr, "GetProcAddress failed: %lu\n", GetLastError());
        FreeLibrary(module);
        return 1;
    }

    // Copy the Windows function pointer representation without a compiler-specific cast.
    // Копіюємо представлення вказівника Windows без специфічного для компілятора приведення.
    decltype(&GCaseGetAbiVersion) getVersion;
    static_assert(sizeof getVersion == sizeof address);
    CopyMemory(&getVersion, &address, sizeof getVersion);
    const auto version = getVersion();
    FreeLibrary(module);
    std::printf("C++ %zu-bit: GCaseGetAbiVersion = %u\n", sizeof(void *) * 8, version);
    return version == G_CASE_ABI_VERSION ? 0 : 1;
}
