#pragma once

#include <g_case/api.h>
#include <string>

namespace g_case {

// Look up an entire paradigm before applying algorithmic rules.
// Шукає повну парадигму перед застосуванням алгоритмічних правил.
enum class DictionaryKind { given, surname, patronymic, position, unit, count };

bool findDictionaryForm(DictionaryKind kind, const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result);
bool isLegacyFixedBeforeHyphen(const std::wstring &name);
std::wstring dictionaryPath();

// A null path selects the default file beside the main DLL.
// Нульовий вказівник вибирає типовий файл поруч з основною DLL.
GCaseStatus reloadDictionary(const std::wstring *absolutePath);

}
