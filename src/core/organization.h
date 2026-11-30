#pragma once

#include <g_case/api.h>
#include <string>

namespace g_case {

// Inflect the head and its preceding modifiers, preserving the dependent tail.
// Відмінює головне слово й попередні означення, зберігаючи залежні слова.
GCaseStatus declineOrganization(const std::wstring &text, int32_t kind,
    int32_t grammaticalCase, std::wstring &result);
GCaseStatus declinePluralOrganization(const std::wstring &text, int32_t kind,
    int32_t grammaticalCase, std::wstring &result);

}
