// IMESources/ExternalEnglishContext.swift 1:1. NSRange 는 UTF-16 좌표 그대로(TSF ACP 좌표와 같은 단위).
#pragma once
#include "Foundation.h"
#include <functional>
namespace haneul {
struct NSRange {
    long long location = 0;
    long long length = 0;
    static constexpr long long notFound = 0x7fffffffffffffffll;   // NSNotFound
    bool operator==(const NSRange&) const = default;
};
struct ExternalEnglishContextClient {
    virtual ~ExternalEnglishContextClient() = default;
    virtual NSRange contextSelection() = 0;
    virtual NSRange contextMarkedRange() = 0;
    virtual std::optional<Str> contextSubstring(NSRange range) = 0;
};
struct ExternalEnglishContext {
    static constexpr int readSpan = 128;
    static constexpr int maximumWordLength = 64;
    static std::optional<Str> capture(ExternalEnglishContextClient& client, bool enabled,
                                      const std::function<bool()>& secureInput,
                                      const std::function<bool(const Str&)>& isKnownEnglishWord);
    static std::optional<Str> previousWord(const Str& before, bool atDocumentStart);
};
} // namespace haneul