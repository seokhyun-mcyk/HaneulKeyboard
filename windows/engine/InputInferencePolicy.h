// Shared/InputInferencePolicy.swift 1:1.
#pragma once
#include "Foundation.h"
namespace haneul {
struct InputInferencePolicy {
    static const Str& externalEnglishContextKey();
    static constexpr bool externalEnglishContextDefault = true;
    static const Str& dictionaryCompoundKey();
    static constexpr bool dictionaryCompoundDefault = true;
    static bool externalEnglishContextEnabled(const UserDefaults& defaults);
    static bool dictionaryCompoundEnabled(const UserDefaults& defaults);
};
} // namespace haneul