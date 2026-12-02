// 배관 점검용 키 처리기(-Engine mini). 두벌식 자모 조합만 하고 영어 변환·되돌리기·슬래시는 없다.
#include "KeyHandler.h"
#include "EngineBridge.h"

namespace {
using haneul::NSRange;

struct HostClient final : haneul::EngineClient {
    haneul::TextInputClient* host;
    explicit HostClient(haneul::TextInputClient* h) : host(h) {}
    void insertText(const std::u16string& t) override {
        if (host) host->insertText(haneul::fromUtf16(t), NSRange{NSRange::notFound, 0});
    }
    void setMarkedText(const std::u16string& t) override {
        if (host) host->setMarkedText(haneul::fromUtf16(t), NSRange{(long long)t.size(), 0}, NSRange{NSRange::notFound, 0});
    }
};

class MiniHandler final : public KeyHandler {
public:
    MiniHandler() : engine_(haneul::CreateEngine()) {}
    void activate(haneul::TextInputClient*) override { engine_->reset(); }
    void deactivate(haneul::TextInputClient* host) override { HostClient c(host); if (host) engine_->commit(c, false); else engine_->reset(); }
    void commitComposition(haneul::TextInputClient* host) override { deactivate(host); }
    bool handle(const haneul::KeyEvent& e, haneul::TextInputClient* host) override {
        HostClient c(host);
        if (secure_ && secure_()) { engine_->commit(c, false); return false; }
        const uint64_t passive = (1ull << 18) | (1ull << 19) | (1ull << 20) | (1ull << 23);
        if (e.keyCode == 51 && !(e.modifierFlags & passive)) return engine_->deleteBackward(c);
        if (!(e.modifierFlags & passive) && e.characters && e.characters->size() == 1) {
            char32_t ch = (*e.characters)[0];
            if (((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) && engine_->handleInput(ch, c)) return true;
        }
        engine_->commit(c, !(e.modifierFlags & passive));
        return false;
    }
    bool hasPendingComposition() const override { return engine_->hasPendingComposition(); }
    void setSecureInputProbe(std::function<bool()> p) override { secure_ = std::move(p); }
private:
    std::unique_ptr<haneul::Engine> engine_;
    std::function<bool()> secure_;
};
}  // namespace

std::unique_ptr<KeyHandler> CreateKeyHandler(const std::wstring&) { return std::make_unique<MiniHandler>(); }
