// IMESources/AutoConvertPolicy.swift 1:1. (Windows: bundle ID 자리에 앱 실행 파일 이름 등을 넣는다)
#pragma once
#include "Foundation.h"
namespace haneul {
struct AutoConvertPolicy {
    static const Str& disabledAppsKey();
    static bool allowed(bool globalEnabled, const StrList& disabledIDs, const std::optional<Str>& clientBundleID);
    static StrList adding(const Str& bundleID, const StrList& list);
    static StrList removing(const Str& bundleID, const StrList& list);
};
} // namespace haneul