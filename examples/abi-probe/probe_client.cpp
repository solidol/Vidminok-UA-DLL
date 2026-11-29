#include <g_case/api.hpp>
#include <cstdio>

int wmain(int argc, wchar_t **argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: g_case_probe_client <absolute DLL path>\n");
        return 2;
    }

    try {
        const g_case::Library library(argv[1]);
        const auto getVersion = library.resolve<decltype(&GCaseGetAbiVersion)>("GCaseGetAbiVersion");
        const auto version = getVersion();
        std::printf("C++ %zu-bit: GCaseGetAbiVersion = %u\n", sizeof(void *) * 8, version);
        return version == G_CASE_ABI_VERSION ? 0 : 1;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
