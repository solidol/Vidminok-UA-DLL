#pragma once

#include <g_case/api.h>
#include <string>

namespace g_case {

// These operations receive validated UTF-16. Full names use surname-first order.
// Операції отримують перевірений UTF-16. ПІБ починається з прізвища.
GCaseStatus declineSurname(const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result);
GCaseStatus declineFullName(const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result);
GCaseStatus getFullNamePart(const std::wstring &name, int32_t part, std::wstring &result);

}
