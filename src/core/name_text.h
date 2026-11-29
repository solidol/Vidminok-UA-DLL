#pragma once

#include <string>
#include <string_view>

namespace g_case {

inline constexpr wchar_t nameApostrophe = L'\u2019';
inline constexpr std::wstring_view upperNameLetters = L"АБВГҐДЕЄЖЗИІЇЙКЛМНОПРСТУФХЦЧШЩЬЮЯ";
inline constexpr std::wstring_view lowerNameLetters = L"абвгґдеєжзиіїйклмнопрстуфхцчшщьюя";

// Normalize only marks between Ukrainian letters. Leave quotation marks around
// a word intact, and collapse adjacent substitutes into one internal apostrophe.
// Нормалізуємо знаки лише між українськими літерами. Зовнішні лапки
// зберігаємо, а послідовність замінників зводимо до одного апострофа.
inline void normalizeNameApostrophes(std::wstring &text) {
    constexpr std::wstring_view substitutes = L"'\x22`\u00B4\u02BB\u02BC\u02B9\u2018\u2019\u201A\u201B\u201C\u201D\u201E\u201F\u2032\u2033\uFF07\u00AB\u00BB";
    const auto isLetter = [](wchar_t letter) {
        return upperNameLetters.find(letter) != upperNameLetters.npos ||
            lowerNameLetters.find(letter) != lowerNameLetters.npos;
    };
    size_t write = 0;
    for (size_t read = 0; read < text.size();) {
        const size_t start = read++;
        if (substitutes.find(text[start]) != substitutes.npos) {
            while (read < text.size() && substitutes.find(text[read]) != substitutes.npos) ++read;
            if (start && read < text.size() && isLetter(text[write - 1]) && isLetter(text[read])) {
                text[write++] = nameApostrophe;
                continue;
            }
        }
        for (size_t index = start; index < read; ++index) text[write++] = text[index];
    }
    text.resize(write);
}

// Mirror an all-uppercase or all-lowercase input when returning dictionary data.
// Зберігаємо суцільні великі або малі літери в результатах зі словника.
inline void matchNameCase(const std::wstring &input, std::wstring &result) {
    const bool hasUpper = input.find_first_of(upperNameLetters) != input.npos;
    const bool hasLower = input.find_first_of(lowerNameLetters) != input.npos;
    if (hasUpper == hasLower) return;
    const auto from = hasUpper ? lowerNameLetters : upperNameLetters;
    const auto to = hasUpper ? upperNameLetters : lowerNameLetters;
    for (auto &letter : result) {
        const auto index = from.find(letter);
        if (index != from.npos) letter = to[index];
    }
}

}
