// IMESources/Contractions.swift + AlphanumericWords.swift + MeasurementUnits.swift + AutoConvertPolicy.swift
// + Shared/InputInferencePolicy.swift 1:1 (작은 순수 모듈 모음).
#include "Contractions.h"
#include "AlphanumericWords.h"
#include "MeasurementUnits.h"
#include "AutoConvertPolicy.h"
#include "InputInferencePolicy.h"
#include "KoreanDictionary.h"

namespace haneul {

// ---------------- Contractions ----------------
bool Contractions::isApostrophe(Char c) { return c == U'\'' || c == 0x2019; }

Str Contractions::normalizedKey(const Str& keys) {
    Str out;
    for (Char c : keys) {
        if (isApostrophe(c)) { out += U'\''; continue; }
        Str l = lowercasedChar(c);
        out += l.empty() ? c : l[0];
    }
    return out;
}

std::optional<Contractions::Parts> Contractions::split(const Str& keys) {
    for (size_t i = 0; i < keys.size(); ++i) {
        if (isApostrophe(keys[i])) return Parts{keys.substr(0, i), keys.substr(i + 1)};
    }
    return std::nullopt;
}

bool Contractions::matchesDictionary(const Str& keys) { return words().count(normalizedKey(keys)) > 0; }

bool Contractions::hasAllowedSuffix(const Str& keys) {
    auto parts = split(keys);
    if (!parts) return false;
    return allowedSuffixes().count(normalizedKey(parts->suffix)) > 0;
}

const StrSet& Contractions::allowedSuffixes() {
    static const StrSet s = {U"", U"s", U"d", U"m", U"t", U"re", U"ve", U"ll"};
    return s;
}

const StrSet& Contractions::words() {
    static const StrSet s = {
        U"i'm", U"i'll", U"i've", U"i'd",
        U"you're", U"you'll", U"you've", U"you'd",
        U"we're", U"we'll", U"we've", U"we'd",
        U"they're", U"they'll", U"they've", U"they'd",
        U"he's", U"he'll", U"he'd",
        U"she's", U"she'll", U"she'd",
        U"it's", U"it'll", U"it'd",
        U"isn't", U"aren't", U"wasn't", U"weren't",
        U"don't", U"doesn't", U"didn't",
        U"can't", U"couldn't", U"won't", U"wouldn't", U"shouldn't",
        U"hasn't", U"haven't", U"hadn't",
        U"mustn't", U"needn't", U"shan't", U"ain't",
        U"that's", U"that'll", U"that'd",
        U"what's", U"what'll",
        U"who's", U"who'll",
        U"there's", U"there'll",
        U"here's", U"where's", U"how's", U"when's", U"why's",
        U"let's",
        U"o'clock", U"y'all", U"ma'am",
    };
    return s;
}

// ---------------- AlphanumericWords ----------------
const StrSet& AlphanumericWords::words() {
    static const StrSet s = {U"800t", U"t800", U"a24", U"a16z", U"a7r"};
    return s;
}
static const StrSet& alphanumericPrefixes() {
    static const StrSet s = [] {
        StrSet r;
        for (auto& w : AlphanumericWords::words())
            for (size_t n = 1; n <= w.size(); ++n) r.insert(w.substr(0, n));
        return r;
    }();
    return s;
}
bool AlphanumericWords::isDigit(Char c) { return isASCII(c) && isNumber(c); }
bool AlphanumericWords::contains(const Str& keys) { return words().count(lowercased(keys)) > 0; }
bool AlphanumericWords::hasPrefix(const Str& keys) { return alphanumericPrefixes().count(lowercased(keys)) > 0; }

// ---------------- MeasurementUnits ----------------
const StrSet& MeasurementUnits::symbols() {
    static const StrSet s = [] {
        Str text = UR"(
        m mm cm dm km um nm pm angstrom in ft yd mi nmi mil
        g kg mg ug ng oz lb lbs t ton
        L l ml mL cl cL dl dL hl hL kl kL ul uL cc pt qt gal floz
        s ms us ns ps min h hr d wk
        Hz kHz MHz GHz THz hz khz mhz ghz thz fps rpm
        K mol mmol umol nmol cd rad sr
        N mN kN MN Pa hPa kPa MPa GPa bar mbar psi atm Torr torr
        J mJ kJ MJ GJ cal kcal eV keV MeV GeV
        W mW kW MW GW Wh mWh kWh MWh
        A mA uA nA Ah mAh C V mV kV F uF nF pF ohm kohm Mohm S mS H mH
        Wb T mT lm lx Bq kBq MBq Gy mGy Sv mSv uSv kat ha acre
        bit B KB MB GB TB PB KiB MiB GiB TiB PiB kb mb gb tb pb
        bps kbps Mbps Gbps mbps gbps dpi ppi px mp MP Mp em rem dB dBA ppm ppb ppt
        )";
        StrList parts = splitWhitespace(text);
        return StrSet(parts.begin(), parts.end());
    }();
    return s;
}
bool MeasurementUnits::contains(const Str& raw) { return symbols().count(raw) > 0; }
const StrSet& MeasurementUnits::quantityOnlySymbols() {
    static const StrSet s = {U"nm", U"kb", U"mb", U"gb", U"tb", U"pb"};
    return s;
}
const StrSet& MeasurementUnits::attachedOverKoreanWord() {
    static const StrSet s = {U"gb", U"tb"};
    return s;
}
bool MeasurementUnits::isQuantity(const Str& raw) {
    StrList parts = haneul::split(raw, U'.', false);
    if (parts.size() < 1 || parts.size() > 2) return false;
    for (auto& p : parts) {
        if (p.empty()) return false;
        for (Char c : p) if (!AlphanumericWords::isDigit(c)) return false;
    }
    return true;
}
std::optional<MeasurementUnits::Quantity> MeasurementUnits::splitQuantity(const Str& raw) {
    size_t n = 0;
    while (n < raw.size() && (AlphanumericWords::isDigit(raw[n]) || raw[n] == U'.')) ++n;
    Str amount = raw.substr(0, n);
    Str unit = raw.substr(n);
    if (!isQuantity(amount) || !contains(unit)) return std::nullopt;
    return Quantity{amount, unit};
}
bool MeasurementUnits::allowsAfterQuantity(const Str& unit, const Str& hangul, bool attached) {
    if (!contains(unit) || !KoreanDictionary::isLoaded()) return false;
    if (!KoreanDictionary::contains(hangul)) return true;
    if (attached && attachedOverKoreanWord().count(unit)) return true;
    static const Str qwertop = U"QWERTOP";
    for (Char c : unit)
        if (isUppercase(c) && qwertop.find(c) == Str::npos) return true;
    return false;
}

// ---------------- AutoConvertPolicy ----------------
const Str& AutoConvertPolicy::disabledAppsKey() { static const Str k = U"haneul.disabledAppBundleIDs"; return k; }
static std::optional<Str> normalizedBundleID(const std::optional<Str>& bundleID) {
    if (!bundleID) return std::nullopt;
    Str trimmed = trimmingWhitespacesAndNewlines(*bundleID);
    if (trimmed.empty()) return std::nullopt;
    return trimmed;
}
// caseInsensitiveCompare == .orderedSame
static bool sameIgnoringCase(const Str& a, const Str& b) { return lowercased(a) == lowercased(b); }
bool AutoConvertPolicy::allowed(bool globalEnabled, const StrList& disabledIDs, const std::optional<Str>& clientBundleID) {
    if (!globalEnabled) return false;
    auto id = normalizedBundleID(clientBundleID);
    if (!id) return true;
    for (auto& d : disabledIDs) {
        auto n = normalizedBundleID(d);
        if (n && sameIgnoringCase(*n, *id)) return false;
    }
    return true;
}
StrList AutoConvertPolicy::adding(const Str& bundleID, const StrList& list) {
    auto id = normalizedBundleID(bundleID);
    if (!id) return list;
    for (auto& d : list) {
        auto n = normalizedBundleID(d);
        if (n && sameIgnoringCase(*n, *id)) return list;
    }
    StrList r = list;
    r.push_back(*id);
    return r;
}
StrList AutoConvertPolicy::removing(const Str& bundleID, const StrList& list) {
    auto id = normalizedBundleID(bundleID);
    if (!id) return list;
    StrList r;
    for (auto& d : list) {
        auto n = normalizedBundleID(d);
        if (!(n && sameIgnoringCase(*n, *id))) r.push_back(d);
    }
    return r;
}

// ---------------- InputInferencePolicy ----------------
const Str& InputInferencePolicy::externalEnglishContextKey() { static const Str k = U"haneul.externalEnglishContextEnabled"; return k; }
const Str& InputInferencePolicy::dictionaryCompoundKey() { static const Str k = U"haneul.dictionaryCompoundEnabled"; return k; }
bool InputInferencePolicy::externalEnglishContextEnabled(const UserDefaults& defaults) {
    auto v = defaults.object(externalEnglishContextKey());
    if (v && v->asBool()) return *v->asBool();
    return externalEnglishContextDefault;
}
bool InputInferencePolicy::dictionaryCompoundEnabled(const UserDefaults& defaults) {
    auto v = defaults.object(dictionaryCompoundKey());
    if (v && v->asBool()) return *v->asBool();
    return dictionaryCompoundDefault;
}

} // namespace haneul
