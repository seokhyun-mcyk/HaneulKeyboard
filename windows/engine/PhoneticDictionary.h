// IMESources/PhoneticDictionary.swift 1:1. load(data:) throws → C++ 예외 PhoneticDictionary::LoadError 또는 DecodingError.
#pragma once
#include "Foundation.h"
namespace haneul {
struct DecodingError {};   // JSONDecoder 실패
struct PhoneticDictionary {
    struct Entry {
        Str hangul;
        Str english;
        Str category;
        std::optional<Str> subcategory;
        bool operator==(const Entry&) const = default;
    };
    enum class LoadError { invalidSchema, invalidEntry, duplicateEntry };
    std::vector<Entry> entries;
    static const PhoneticDictionary& empty();
    static const PhoneticDictionary& bundled();   // ResourceLocator 아래 phonetic_dictionary.json, 없거나 손상이면 empty
    static PhoneticDictionary load(const Data& data);   // throws LoadError / DecodingError
    std::optional<Str> english(const Str& hangul) const;
    static bool isBoundary(const std::optional<Str>& neighbor);
private:
    std::unordered_map<Str, Str> index;
};
} // namespace haneul