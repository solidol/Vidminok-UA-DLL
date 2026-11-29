#pragma once

#include <g_case/api.h>
#include <windows.h>
#include <cstring>
#include <stdexcept>

namespace g_case {

// Owns one DLL reference. Callers supply a trusted absolute filename.
// Володіє одним посиланням на DLL. Клієнт передає довірений абсолютний шлях.
class Library {
public:
    explicit Library(const wchar_t *absolutePath)
        : module_(LoadLibraryExW(absolutePath, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) {
        if (!module_) throw std::runtime_error("Cannot load g_case.dll");
    }

    ~Library() { FreeLibrary(module_); }
    Library(const Library &) = delete;
    Library &operator=(const Library &) = delete;

    template <typename Function>
    Function resolve(const char *exportName) const {
        const FARPROC address = GetProcAddress(module_, exportName);
        if (!address) throw std::runtime_error(exportName);
        Function function;
        static_assert(sizeof function == sizeof address, "Unexpected Windows pointer size");
        std::memcpy(&function, &address, sizeof function);
        return function;
    }

private:
    HMODULE module_;
};

}
