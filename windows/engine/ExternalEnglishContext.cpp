// IMESources/ExternalEnglishContext.swift 1:1 (NSString 연산은 UTF-16 단위 그대로).
#include "ExternalEnglishContext.h"
#include "Contractions.h"
#include "MeasurementUnits.h"

namespace haneul {

static bool isContinuationBoundary(char16_t c) { return c == 0x20 || c == 0x2C; }
static bool isEnglishToken(char16_t c) { return (c >= 0x41 && c <= 0x5A) || (c >= 0x61 && c <= 0x7A) || c == 0x27 || c == 0x2019; }
static bool isLeftBoundary(char16_t c) {
    static const char16_t list[] = {0x20, 0x09, 0x0A, 0x0D, 0x2C, 0x2E, 0x3B, 0x3A, 0x21, 0x3F, 0x28, 0x5B, 0x7B, 0x22, 0x201C};
    for (char16_t x : list) if (x == c) return true;
    return false;
}

std::optional<Str> ExternalEnglishContext::capture(ExternalEnglishContextClient& client, bool enabled,
                                                   const std::function<bool()>& secureInput,
                                                   const std::function<bool(const Str&)>& isKnownEnglishWord) {
    if (!enabled || secureInput()) return std::nullopt;
    NSRange selection = client.contextSelection();
    if (secureInput() || selection.location == NSRange::notFound || selection.location <= 0 || selection.length != 0) return std::nullopt;
    NSRange marked = client.contextMarkedRange();
    if (secureInput() || marked.length != 0) return std::nullopt;
    long long start = std::max<long long>(0, selection.location - readSpan);
    NSRange range{start, selection.location - start};
    auto before = client.contextSubstring(range);
    if (!before || secureInput() || utf16Length(*before) != range.length) return std::nullopt;
    auto word = previousWord(*before, start == 0);
    if (!word || !isKnownEnglishWord(*word)) return std::nullopt;
    if (secureInput() || !(client.contextSelection() == selection) || secureInput()) return std::nullopt;
    return word;
}

std::optional<Str> ExternalEnglishContext::previousWord(const Str& before, bool atDocumentStart) {
    std::u16string text = toUtf16(before);
    long long length = (long long)text.size();
    if (length <= 0 || length > readSpan) return std::nullopt;
    long long end = length;
    while (end > 0 && isContinuationBoundary(text[end - 1])) end -= 1;
    if (!(end < length) || !(end > 0)) return std::nullopt;
    long long start = end;
    while (start > 0 && isEnglishToken(text[start - 1])) start -= 1;
    if (!(end - start > 0) || !(end - start <= maximumWordLength) || !(start > 0 || atDocumentStart)) return std::nullopt;
    if (start > 0) {
        if (!isLeftBoundary(text[start - 1])) return std::nullopt;
    }
    Str token = fromUtf16(text.substr(start, end - start));
    const Str& characters = token;
    if (characters.empty() || !isASCII(characters.front()) || !isLetter(characters.front()) ||
        !isASCII(characters.back()) || !isLetter(characters.back()))
        return std::nullopt;
    for (size_t i = 0; i < characters.size(); ++i) {
        if (!Contractions::isApostrophe(characters[i])) continue;
        if (!(i > 0 && i + 1 < characters.size() && isASCII(characters[i - 1]) && isLetter(characters[i - 1]) &&
              isASCII(characters[i + 1]) && isLetter(characters[i + 1])))
            return std::nullopt;
    }
    Str normalized = Contractions::normalizedKey(characters);
    if (MeasurementUnits::contains(token) || MeasurementUnits::contains(normalized)) {
        long long amountEnd = start;
        while (amountEnd > 0 && text[amountEnd - 1] == 0x20) amountEnd -= 1;
        long long amountStart = amountEnd;
        while (amountStart > 0) {
            char16_t character = text[amountStart - 1];
            if (!((character >= 0x30 && character <= 0x39) || character == 0x2E)) break;
            amountStart -= 1;
        }
        if (amountStart < amountEnd && MeasurementUnits::isQuantity(fromUtf16(text.substr(amountStart, amountEnd - amountStart))))
            return std::nullopt;
    }
    return normalized;
}

} // namespace haneul
