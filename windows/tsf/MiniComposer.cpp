// 임시 엔진: 두벌식 자판 → 한글 조합만 한다(영어 자동 변환 없음). TSF 배관 확인용.
// windows/engine 의 KoreanComposer 가 붙으면 빌드에서 이 파일을 빼고 EngineAdapter.cpp 를 넣는다.
#include "EngineBridge.h"
#include <vector>

namespace haneul {
namespace {

// 호환 자모(U+3131..) 기준
const char16_t kCho[19] = {0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143, 0x3145,
                           0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E};
const char16_t kJong[28] = {0,      0x3131, 0x3132, 0x3133, 0x3134, 0x3135, 0x3136, 0x3137, 0x3139, 0x313A,
                            0x313B, 0x313C, 0x313D, 0x313E, 0x313F, 0x3140, 0x3141, 0x3142, 0x3144, 0x3145,
                            0x3146, 0x3147, 0x3148, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E};

int choIndex(char16_t c) { for (int i = 0; i < 19; ++i) if (kCho[i] == c) return i; return -1; }
int jongIndex(char16_t c) { for (int i = 1; i < 28; ++i) if (kJong[i] == c) return i; return -1; }
bool isVowel(char16_t c) { return c >= 0x314F && c <= 0x3163; }
int jungIndex(char16_t c) { return c - 0x314F; }

char16_t mapKey(char32_t k) {
    switch (k) {
    case 'q': return 0x3142; case 'Q': return 0x3143; case 'w': return 0x3148; case 'W': return 0x3149;
    case 'e': return 0x3137; case 'E': return 0x3138; case 'r': return 0x3131; case 'R': return 0x3132;
    case 't': return 0x3145; case 'T': return 0x3146; case 'o': return 0x3150; case 'O': return 0x3152;
    case 'p': return 0x3154; case 'P': return 0x3156;
    }
    if (k >= 'A' && k <= 'Z') k = k - 'A' + 'a';
    switch (k) {
    case 'y': return 0x315B; case 'u': return 0x3155; case 'i': return 0x3151; case 'a': return 0x3141;
    case 's': return 0x3134; case 'd': return 0x3147; case 'f': return 0x3139; case 'g': return 0x314E;
    case 'h': return 0x3157; case 'j': return 0x3153; case 'k': return 0x314F; case 'l': return 0x3163;
    case 'z': return 0x314B; case 'x': return 0x314C; case 'c': return 0x314A; case 'v': return 0x314D;
    case 'b': return 0x3160; case 'n': return 0x315C; case 'm': return 0x3161;
    case 'q': return 0x3142; case 'w': return 0x3148; case 'e': return 0x3137; case 'r': return 0x3131;
    case 't': return 0x3145; case 'o': return 0x3150; case 'p': return 0x3154;
    }
    return 0;
}

int combineJung(int a, int b) {
    if (a == 8 && b == 0) return 9;   // ㅗ+ㅏ
    if (a == 8 && b == 1) return 10;  // ㅗ+ㅐ
    if (a == 8 && b == 20) return 11; // ㅗ+ㅣ
    if (a == 13 && b == 4) return 14; // ㅜ+ㅓ
    if (a == 13 && b == 5) return 15; // ㅜ+ㅔ
    if (a == 13 && b == 20) return 16;// ㅜ+ㅣ
    if (a == 18 && b == 20) return 19;// ㅡ+ㅣ
    return -1;
}
char16_t combineJong(char16_t a, char16_t b) {
    struct P { char16_t a, b, r; };
    static const P t[] = {{0x3131, 0x3145, 0x3133}, {0x3134, 0x3148, 0x3135}, {0x3134, 0x314E, 0x3136},
                          {0x3139, 0x3131, 0x313A}, {0x3139, 0x3141, 0x313B}, {0x3139, 0x3142, 0x313C},
                          {0x3139, 0x3145, 0x313D}, {0x3139, 0x314C, 0x313E}, {0x3139, 0x314D, 0x313F},
                          {0x3139, 0x314E, 0x3140}, {0x3142, 0x3145, 0x3144}};
    for (auto &p : t) if (p.a == a && p.b == b) return p.r;
    return 0;
}

struct Syllable {
    int cho = -1, jung = -1;
    char16_t jong = 0;        // 호환 자모, 0=없음
    char16_t lastJongPart = 0;// 겹받침이면 마지막에 더해진 자음
    char16_t jongFirst = 0;   // 겹받침이면 앞 자음
    std::vector<char16_t> keys;
    bool empty() const { return cho < 0 && jung < 0; }
    std::u16string text() const {
        if (cho >= 0 && jung >= 0) {
            int jo = jong ? jongIndex(jong) : 0;
            return std::u16string(1, char16_t(0xAC00 + (cho * 21 + jung) * 28 + jo));
        }
        if (cho >= 0) return std::u16string(1, kCho[cho]);
        if (jung >= 0) return std::u16string(1, char16_t(0x314F + jung));
        return u"";
    }
};

class MiniComposer final : public Engine {
public:
    bool handleInput(char32_t keyChar, EngineClient &client) override {
        char16_t j = mapKey(keyChar);
        if (!j) return false;
        add(j);
        client.setMarkedText(marked());
        return true;
    }
    bool deleteBackward(EngineClient &client) override {
        if (!hasPendingComposition()) return false;
        if (!cur_.keys.empty()) {
            std::vector<char16_t> keys = cur_.keys;
            keys.pop_back();
            cur_ = Syllable{};
            for (char16_t k : keys) tryAdd(cur_, k);
        } else if (!word_.empty()) {
            word_.pop_back();
        }
        client.setMarkedText(marked());
        return true;
    }
    void commit(EngineClient &client, bool /*convertEnglish*/) override {
        std::u16string t = marked();
        reset();
        if (!t.empty()) client.insertText(t);
        else client.setMarkedText(u"");
    }
    bool hasPendingComposition() const override { return !word_.empty() || !cur_.empty(); }
    void reset() override { word_.clear(); cur_ = Syllable{}; }

private:
    std::u16string marked() const { return word_ + cur_.text(); }

    // 현재 음절에 들어가면 true, 새 음절로 넘겨야 하면 false(상태 변경 없음).
    static bool tryAdd(Syllable &s, char16_t j) {
        if (isVowel(j)) {
            int v = jungIndex(j);
            if (s.jung < 0 && s.jong == 0) { s.jung = v; s.keys.push_back(j); return true; }
            if (s.jung >= 0 && s.jong == 0) {
                int c = combineJung(s.jung, v);
                if (c >= 0) { s.jung = c; s.keys.push_back(j); return true; }
            }
            return false;
        }
        if (s.empty()) { s.cho = choIndex(j); s.keys.push_back(j); return s.cho >= 0; }
        if (s.jung < 0) return false;           // 초성만 있는데 또 자음
        if (s.cho < 0) return false;            // 모음 단독 뒤 자음 → 새 음절
        if (s.jong == 0) {
            if (jongIndex(j) < 0) return false; // ㄸㅃㅉ
            s.jong = j; s.jongFirst = 0; s.lastJongPart = j; s.keys.push_back(j); return true;
        }
        if (s.jongFirst == 0) {
            char16_t c = combineJong(s.jong, j);
            if (c) { s.jongFirst = s.jong; s.lastJongPart = j; s.jong = c; s.keys.push_back(j); return true; }
        }
        return false;
    }

    void add(char16_t j) {
        if (tryAdd(cur_, j)) return;
        if (isVowel(j) && cur_.jong != 0 && cur_.cho >= 0) {
            // 받침을 다음 음절 초성으로 넘긴다(겹받침이면 뒤 자음만).
            char16_t moved = cur_.lastJongPart;
            cur_.keys.pop_back();
            if (cur_.jongFirst) { cur_.jong = cur_.jongFirst; cur_.jongFirst = 0; cur_.lastJongPart = cur_.jong; }
            else { cur_.jong = 0; cur_.lastJongPart = 0; }
            word_ += cur_.text();
            cur_ = Syllable{};
            tryAdd(cur_, moved);
            tryAdd(cur_, j);
            return;
        }
        word_ += cur_.text();
        cur_ = Syllable{};
        tryAdd(cur_, j);
    }

    std::u16string word_;
    Syllable cur_;
};

}  // namespace

std::unique_ptr<Engine> CreateEngine() { return std::make_unique<MiniComposer>(); }

}  // namespace haneul
