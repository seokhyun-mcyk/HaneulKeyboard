// 설정 저장소: macOS defaults 도메인(com.hyunjincho.inputmethod.haneul) 대신 HKCU\Software\HaneulKeyboard.
// 값 이름은 맥 키 이름 그대로(바꾸지 않는다 — HaneulDefaultsKeys.swift 의 약속과 같다).
//
//   값 이름                                 맥 타입     레지스트리
//   haneul.autoEnglishEnabled               Bool        REG_DWORD 0/1  (없으면 켜짐)
//   haneul.disabledAppBundleIDs             [String]    REG_MULTI_SZ   (Windows: 앱 실행 파일 이름, 예 notepad.exe)
//   haneul.slashEnglishEnabled              Bool        REG_DWORD
//   haneul.revertKey                        String      REG_SZ         (shiftSpace | optionSpace | controlShiftSpace | optionShiftSpace)
//   haneul.phoneticConversionEnabled        Bool        REG_DWORD
//   haneul.externalEnglishContextEnabled    Bool        REG_DWORD
//   haneul.dictionaryCompoundEnabled        Bool        REG_DWORD
//   haneul.personalDict.force               [String]    REG_MULTI_SZ
//   haneul.personalDict.block               [String]    REG_MULTI_SZ
//   haneul.recentReverts                    [[String:String]]  REG_MULTI_SZ, 항목마다 "한글<US>영어" (US = U+001F)
// 그 밖의 REG_DWORD 는 Bool, REG_QWORD 는 정수, REG_SZ 는 문자열로 읽는다.
#pragma once
#include "../engine/Foundation.h"
#include <cstdint>
#include <map>
#include <vector>

namespace haneul {

namespace SettingsKeys {
inline const char32_t* autoEnglishEnabled = U"haneul.autoEnglishEnabled";
inline const char32_t* disabledApps = U"haneul.disabledAppBundleIDs";
inline const char32_t* slashEnglishEnabled = U"haneul.slashEnglishEnabled";
inline const char32_t* revertKey = U"haneul.revertKey";
inline const char32_t* phoneticConversionEnabled = U"haneul.phoneticConversionEnabled";
inline const char32_t* externalEnglishContextEnabled = U"haneul.externalEnglishContextEnabled";
inline const char32_t* dictionaryCompoundEnabled = U"haneul.dictionaryCompoundEnabled";
inline const char32_t* personalForce = U"haneul.personalDict.force";
inline const char32_t* personalBlock = U"haneul.personalDict.block";
inline const char32_t* recentReverts = U"haneul.recentReverts";
}

constexpr unsigned kRegSz = 1, kRegDword = 4, kRegMultiSz = 7, kRegQword = 11;

struct RegistryValue {
    unsigned type;
    std::vector<uint8_t> data;   // 레지스트리에 그대로 쓰는 바이트(UTF-16LE 문자열·DWORD 등)
};

// 순수 변환(시험 대상). 모르는 형식은 nullopt.
std::optional<AnyValue> decodeRegistryValue(const Str& name, unsigned type, const std::vector<uint8_t>& data);
std::optional<RegistryValue> encodeRegistryValue(const Str& name, const AnyValue& value);

// HKCU\Software\HaneulKeyboard 읽기·쓰기(Windows 전용, 실패는 조용히 빈 값).
std::map<Str, AnyValue> loadRegistrySettings();
bool saveRegistrySetting(const Str& name, const AnyValue& value);

// 설정이 바뀌었는지 싸게 확인(RegNotifyChangeKeyValue). 처음 부르면 true.
class RegistryChangeWatcher {
public:
    RegistryChangeWatcher();
    ~RegistryChangeWatcher();
    bool changed();
private:
    void* key_ = nullptr;
    void* event_ = nullptr;
    bool first_ = true;
    void arm();
};

}  // namespace haneul
