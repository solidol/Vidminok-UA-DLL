#include "dictionary.h"
#include "../core/name_text.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <filesystem>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace g_case {
namespace {

constexpr DWORD maxDictionaryBytes = 1024 * 1024;
constexpr int resourceId = 101;
int moduleAnchor;

using Paradigm = std::array<std::wstring, 7>;
using Key = std::pair<int32_t, std::wstring>;

struct KeyLess {
    bool operator()(const Key &left, const Key &right) const {
        if (left.first != right.first) {
            return left.first < right.first;
        }
        return CompareStringOrdinal(left.second.c_str(), -1, right.second.c_str(), -1,
            TRUE) == CSTR_LESS_THAN;
    }
};

using Dictionary = std::map<Key, Paradigm, KeyLess>;
using Dictionaries = std::array<Dictionary, static_cast<size_t>(DictionaryKind::count)>;

struct WordLess {
    bool operator()(const std::wstring &left, const std::wstring &right) const {
        return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    }
};

struct ExternalDictionary {
    Dictionaries forms;
    std::set<std::wstring, WordLess> indeclinable;
    std::set<std::wstring, WordLess> fixedBeforeHyphen;
};

struct DictionaryState {
    std::mutex mutex;
    bool initialized = false;
    bool externalLoaded = false;
    bool explicitSource = false;
    ExternalDictionary external;
    std::wstring path;
};

DictionaryState &state() {
    static DictionaryState value;
    return value;
}

HMODULE currentModule() {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&moduleAnchor), &module);
    return module;
}

// Parse into a fresh table. Duplicate keys, missing forms and invalid UTF-8
// reject the entire file so a partial edit can never replace active data.
// Розбираємо файл у нову таблицю. Дублікати ключів, пропущені форми й
// некоректний UTF-8 відхиляють увесь файл, щоб часткова зміна не стала активною.
bool parseDictionary(std::string_view bytes, Dictionaries &result) {
    if (bytes.substr(0, 3) == "\xEF\xBB\xBF") {
        bytes.remove_prefix(3);
    }
    if (bytes.empty()) {
        return true;
    }
    const int length = static_cast<int>(bytes.size());
    const int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        bytes.data(), length, nullptr, 0);
    if (!units) {
        return false;
    }
    std::wstring text(units, L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), length,
            text.data(), units) != units || text.find(L'\0') != text.npos) {
        return false;
    }

    std::wstring_view remaining(text);
    while (!remaining.empty()) {
        const auto newline = remaining.find(L'\n');
        auto line = remaining.substr(0, newline);
        remaining.remove_prefix(newline == remaining.npos ? remaining.size() : newline + 1);
        if (!line.empty() && line.back() == L'\r') {
            line.remove_suffix(1);
        }
        if (line.empty() || line.front() == L'#') {
            continue;
        }
        // Unprefixed male/female records keep their original given-name meaning.
        // Записи male/female без префікса, як і раніше, означають особові імена.
        auto tab = line.find(L'\t');
        if (tab == line.npos) return false;
        auto field = line.substr(0, tab);
        line.remove_prefix(tab + 1);
        constexpr std::wstring_view labels[] = {
            L"given", L"surname", L"patronymic", L"position", L"unit",
            L"plural_given", L"plural_surname", L"plural_patronymic", L"plural_position", L"plural_unit",
            L"variant_given", L"variant_surname", L"variant_patronymic", L"variant_position", L"variant_unit",
        };
        static_assert(std::size(labels) == static_cast<size_t>(DictionaryKind::count));
        size_t kind = 0;
        while (kind < std::size(labels) && labels[kind] != field) ++kind;
        const bool typed = kind != std::size(labels);
        if (!typed) kind = 0;
        const bool personal = kind % 5 < 3;
        const bool separateKey = kind >= static_cast<size_t>(DictionaryKind::pluralGiven);

        int32_t sex = G_CASE_SEX_AUTO;
        if (typed && personal) {
            tab = line.find(L'\t');
            if (tab == line.npos) return false;
            field = line.substr(0, tab);
            line.remove_prefix(tab + 1);
        }
        if (personal) {
            if (field == L"male") sex = G_CASE_SEX_MALE;
            else if (field == L"female") sex = G_CASE_SEX_FEMALE;
            else return false;
        }

        std::wstring lemma;
        if (separateKey) {
            tab = line.find(L'\t');
            if (tab == line.npos || tab == 0 || line.substr(0, tab).find(L'\r') != line.npos) return false;
            lemma = line.substr(0, tab);
            if (personal) normalizeNameApostrophes(lemma);
            line.remove_prefix(tab + 1);
        }
        Paradigm forms;
        for (size_t index = 0; index < forms.size(); ++index) {
            const auto separator = line.find(L'\t');
            const auto form = line.substr(0, separator);
            const bool last = index + 1 == forms.size();
            if (form.empty() || form.find(L'\r') != form.npos || last != (separator == line.npos)) {
                return false;
            }
            forms[index] = form;
            if (personal) {
                normalizeNameApostrophes(forms[index]);
            }
            if (!last) {
                line.remove_prefix(separator + 1);
            }
        }
        Key key{sex, separateKey ? std::move(lemma) : forms.front()};
        if (!result[kind].emplace(std::move(key), std::move(forms)).second) {
            return false;
        }
    }
    return true;
}

const Dictionaries &builtinDictionary() {
    static const Dictionaries value = [] {
        const HMODULE module = currentModule();
        const HRSRC resource = module ? FindResourceW(module, MAKEINTRESOURCEW(resourceId),
            MAKEINTRESOURCEW(10)) : nullptr;
        const HGLOBAL loaded = resource ? LoadResource(module, resource) : nullptr;
        const auto *bytes = loaded ? static_cast<const char *>(LockResource(loaded)) : nullptr;
        Dictionaries dictionary;
        if (!bytes || !parseDictionary({bytes, SizeofResource(module, resource)}, dictionary)) {
            throw std::runtime_error("Invalid GCase dictionary resource");
        }
        return dictionary;
    }();
    return value;
}

// The Delphi file contains rule flags rather than full paradigms. Import the
// indeclinable and fixed-before-hyphen sections. Other flags need rule ports.
// Файл Delphi містить ознаки правил. Імпортуємо невідмінювані слова
// та компоненти, що залишаються незмінними перед дефісом.
// Інші секції потребують перенесення відповідних правил.
bool parseLegacyDictionary(std::string_view bytes, ExternalDictionary &result) {
    if (bytes.empty()) return true;
    const bool utf8 = bytes.substr(0, 3) == "\xEF\xBB\xBF";
    if (utf8) bytes.remove_prefix(3);
    if (bytes.empty()) return true;
    const UINT codePage = utf8 ? CP_UTF8 : 1251;
    const DWORD flags = utf8 ? MB_ERR_INVALID_CHARS : 0;
    const int byteCount = static_cast<int>(bytes.size());
    const int length = MultiByteToWideChar(codePage, flags, bytes.data(), byteCount, nullptr, 0);
    if (!length) return false;
    std::wstring text(length, L'\0');
    if (!MultiByteToWideChar(codePage, flags, bytes.data(), byteCount, text.data(), length) ||
        text.find(L'\0') != text.npos) return false;
    std::wstring_view remaining(text);
    std::set<std::wstring, WordLess> *section = nullptr;
    bool sawSection = false;
    while (!remaining.empty()) {
        const auto newline = remaining.find(L'\n');
        auto line = remaining.substr(0, newline);
        remaining.remove_prefix(newline == remaining.npos ? remaining.size() : newline + 1);
        line = line.substr(0, line.find(L';'));
        const auto first = line.find_first_not_of(L" \t\r");
        if (first == line.npos) continue;
        line = line.substr(first, line.find_last_not_of(L" \t\r") - first + 1);
        if (line.front() == L'[') {
            if (line.size() < 3 || line.back() != L']') return false;
            sawSection = true;
            section = nullptr;
            // Match Ukrainian section names and the historical on-disk aliases.
            // Розпізнаємо українські назви секцій та історичні назви у файлах.
            if (line == L"[НеВідмінюється]" ||
                line == L"\u005b\u041d\u0435\u0421\u043a\u043b\u043e\u043d\u044f\u0435\u0442\u0441\u044f\u005d") section = &result.indeclinable;
            if (line == L"[НеВідмінюєтьсяПередДефісом]" ||
                line == L"\u005b\u041d\u0435\u0421\u043a\u043b\u043e\u043d\u044f\u0435\u0442\u0441\u044f\u041f\u0435\u0440\u0435\u0434\u0414\u0435\u0444\u0438\u0441\u043e\u043c\u005d") section = &result.fixedBeforeHyphen;
        } else if (section) {
            std::wstring entry(line);
            normalizeNameApostrophes(entry);
            section->emplace(std::move(entry));
        }
    }
    return sawSection;
}

GCaseStatus loadFile(const std::wstring &path, ExternalDictionary &result) {
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
            ? G_CASE_DICTIONARY_NOT_FOUND : G_CASE_DICTIONARY_IO_ERROR;
    }
    struct FileGuard {
        HANDLE handle;
        ~FileGuard() { CloseHandle(handle); }
    } guard{file};

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size)) {
        return G_CASE_DICTIONARY_IO_ERROR;
    }
    if (size.QuadPart > maxDictionaryBytes || size.QuadPart < 0) {
        return G_CASE_DICTIONARY_INVALID;
    }
    const auto byteCount = static_cast<DWORD>(size.QuadPart);
    std::string bytes(byteCount, '\0');
    DWORD read = 0;
    if (byteCount && (!ReadFile(file, bytes.data(), byteCount, &read, nullptr) || read != byteCount)) {
        return G_CASE_DICTIONARY_IO_ERROR;
    }
    const auto extension = std::filesystem::path(path).extension().native();
    const bool legacy = CompareStringOrdinal(extension.c_str(), -1, L".dic", -1, TRUE) == CSTR_EQUAL;
    const bool parsed = legacy ? parseLegacyDictionary(bytes, result)
                               : parseDictionary(bytes, result.forms);
    return parsed ? G_CASE_OK : G_CASE_DICTIONARY_INVALID;
}

std::filesystem::path defaultDirectory() {
    wchar_t modulePath[32768];
    const HMODULE module = currentModule();
    constexpr DWORD capacity = sizeof(modulePath) / sizeof(*modulePath);
    const DWORD length = module ? GetModuleFileNameW(module, modulePath, capacity) : 0;
    if (length == 0 || length >= capacity) {
        return {};
    }
    return std::filesystem::path(modulePath).parent_path() / L"data";
}

// Load split files into one candidate so the active data changes atomically.
// Читаємо розділені файли в один набір, щоб оновити активні дані атомарно.
GCaseStatus loadDefaults(ExternalDictionary &candidate, std::wstring &path) {
    const auto directory = defaultDirectory();
    if (directory.empty()) return G_CASE_DICTIONARY_IO_ERROR;
    for (const auto filename : {L"given_names.tsv", L"surnames.tsv"}) {
        const auto source = (directory / filename).native();
        const auto status = loadFile(source, candidate);
        if (status == G_CASE_DICTIONARY_NOT_FOUND) continue;
        if (status != G_CASE_OK) return status;
        if (path.empty()) path = source;
    }
    if (path.empty()) {
        auto fallback = (directory / L"exceptions.txt").native();
        const auto status = loadFile(fallback, candidate);
        if (status != G_CASE_OK && status != G_CASE_DICTIONARY_NOT_FOUND) return status;
        if (status == G_CASE_OK) path = std::move(fallback);
    }
    const auto grammar = (directory / L"grammar_forms.tsv").native();
    const auto status = loadFile(grammar, candidate);
    if (status == G_CASE_OK && path.empty()) path = grammar;
    return status == G_CASE_DICTIONARY_NOT_FOUND && !path.empty() ? G_CASE_OK : status;
}

// Serialize first-use loading and reloads, then publish only a validated table.
// Серіалізуємо початкове читання й перезавантаження та публікуємо лише перевірену таблицю.
GCaseStatus reloadLocked(DictionaryState &current, const std::wstring *explicitPath) {
    std::wstring path;
    if (explicitPath) {
        if (!std::filesystem::path(*explicitPath).is_absolute()) {
            return G_CASE_INVALID_ARGUMENT;
        }
        path = *explicitPath;
    }

    ExternalDictionary candidate;
    const auto status = explicitPath ? loadFile(path, candidate) : loadDefaults(candidate, path);
    if (status == G_CASE_OK) {
        current.external = std::move(candidate);
        current.path.swap(path);
        current.externalLoaded = true;
        current.explicitSource = explicitPath != nullptr;
    } else if (!explicitPath && status == G_CASE_DICTIONARY_NOT_FOUND && !current.externalLoaded) {
        return G_CASE_OK;
    }
    return status;
}

void ensureLoaded(DictionaryState &current) {
    if (!current.initialized) {
        // Explicit reload reports errors. Declension can still use the built-in data.
        // Явне перезавантаження повідомляє про помилки. Відмінювання має вбудовані дані.
        reloadLocked(current, nullptr);
        current.initialized = true;
    }
}

}

std::wstring dictionaryPath() {
    auto &current = state();
    const std::lock_guard<std::mutex> lock(current.mutex);
    ensureLoaded(current);
    if (!current.path.empty()) return current.path;
    const auto directory = defaultDirectory();
    return directory.empty() ? std::wstring{} : (directory / L"given_names.tsv").native();
}

bool isLegacyFixedBeforeHyphen(const std::wstring &name) {
    auto &current = state();
    const std::lock_guard<std::mutex> lock(current.mutex);
    ensureLoaded(current);
    return current.external.fixedBeforeHyphen.find(name) != current.external.fixedBeforeHyphen.end();
}

GCaseStatus reloadDictionary(const std::wstring *absolutePath) {
    auto &current = state();
    const std::lock_guard<std::mutex> lock(current.mutex);
    const auto status = reloadLocked(current, absolutePath);
    if (status == G_CASE_OK) {
        current.initialized = true;
    }
    return status;
}

GCaseStatus reloadCurrentDictionary() {
    auto &current = state();
    const std::lock_guard<std::mutex> lock(current.mutex);
    const auto status = reloadLocked(current, current.explicitSource ? &current.path : nullptr);
    if (status == G_CASE_OK) current.initialized = true;
    return status;
}

int32_t dictionaryPatronymicSex(const std::wstring &name) {
    auto &current = state();
    const std::lock_guard<std::mutex> lock(current.mutex);
    ensureLoaded(current);
    const auto kind = static_cast<size_t>(DictionaryKind::patronymic);
    // Legacy indeclinability flags do not supply a sex for a patronymic.
    // Історичні ознаки невідмінюваності не визначають стать за по батькові.
    for (const auto *forms : {&std::as_const(current.external.forms)[kind], &builtinDictionary()[kind]}) {
        const bool male = forms->find({G_CASE_SEX_MALE, name}) != forms->end();
        const bool female = forms->find({G_CASE_SEX_FEMALE, name}) != forms->end();
        if (male || female) return male == female ? G_CASE_SEX_AUTO
            : (male ? G_CASE_SEX_MALE : G_CASE_SEX_FEMALE);
    }
    return G_CASE_SEX_AUTO;
}

bool findDictionaryForm(DictionaryKind kind, const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result) {
    auto &current = state();
    const std::lock_guard<std::mutex> lock(current.mutex);
    ensureLoaded(current);
    const Key key{sex, name};
    const auto index = static_cast<size_t>(grammaticalCase - 1);
    const auto &forms = current.external.forms[static_cast<size_t>(kind)];
    const auto external = forms.find(key);
    if (external != forms.end()) {
        result = external->second[index];
        matchNameCase(name, result);
        return true;
    }
    if (kind < DictionaryKind::pluralGiven &&
            current.external.indeclinable.find(name) != current.external.indeclinable.end()) {
        result = name;
        return true;
    }
    const auto &builtin = builtinDictionary()[static_cast<size_t>(kind)];
    const auto entry = builtin.find(key);
    if (entry == builtin.end()) {
        return false;
    }
    result = entry->second[index];
    matchNameCase(name, result);
    return true;
}

}
