// InputControllerSessionTests.swift runInputCoreReview1112Scenarios() (1105~1430행) 이식.
static void runInputCoreReview1112Scenarios() {
    auto moveCaretToEnd = [](ProbeClient* h) { h->selection() = NSRange{(long long)h->text().size(), 0}; };
    auto clickTo = [](ProbeClient* h, long long location) { h->selection() = NSRange{location, 0}; };
    auto shiftSpace = [](InputController* c, ProbeClient* h, double gap = 1) -> bool { return press(c, h, " ", 49, shift, true, gap); };
    auto typeMixed = [](const std::string& script, InputController* c, ProbeClient* h) {
        for (char32_t ch : fromUtf8(script)) {
            uint16_t code = 0xFFFF;
            switch (ch) {
            case '1': code = 18; break; case '2': code = 19; break; case '3': code = 20; break; case '4': code = 21; break;
            case '5': code = 23; break; case '6': code = 22; break; case '7': code = 26; break; case '8': code = 28; break;
            case '9': code = 25; break; case '0': code = 29; break;
            }
            if (code != 0xFFFF) press(c, h, std::optional<U16>(toUtf16(Str(1, ch))), code);
            else if (ch == U' ') press(c, h, " ", 49);
            else if (ch == U'⌫') (void)press(c, h, "\x7f", 51, 0, false);
            else typeKeys(Str(1, ch), c, h);
        }
    };

    // F-1: Shift로 친 글자 키 바로 뒤 0.35초 안의 Shift+Space는 변환 단축키가 아니라 스페이스다.
    for (auto [keys, hangul, english] : std::vector<std::tuple<std::string, const char*, const char*>>{
             {"tprP", "세계", "world"}, {"rhksrP", "관계", "relationship"}, {"eksrP", "단계", "stage"}, {"qkR", "밖", "outside"}, {"ckfP", "차례", "turn"}}) {
        for (double gap : {0.05, 0.34}) {
            auto [c, h] = fresh(); h->setField(0, "앞말 ");
            typeKeys(keys.c_str(), c, h);
            check(h->text() == T("앞말 ") + T(hangul), "rollover_precondition_" + keys);
            check(!shiftSpace(c, h, gap), "rollover_composing_passes_space_" + keys + "_" + D(gap));
            check(h->text() == T("앞말 ") + T(hangul) + T(" "), "rollover_composing_space_" + keys + "_" + D(gap));
            typeKeys("dugod", c, h);
            check(h->text() == T("앞말 ") + T(hangul) + T(" 여행"), "rollover_composing_next_word_" + keys + "_" + D(gap));
            result("rollover_composing_" + keys + "_" + D(gap), c, h);
        }
        auto [c, h] = fresh(); h->setField(0, "앞말 ");
        typeKeys(keys.c_str(), c, h);
        check(shiftSpace(c, h, 0.36), "rollover_late_consumed_" + keys);
        check(h->text() == T("앞말 ") + T(english), "rollover_late_converts_" + keys);
        result("rollover_late_" + keys, c, h);
    }
    for (auto [mark, code] : std::vector<std::pair<std::string, uint16_t>>{{"?", 44}, {"!", 18}, {")", 29}, {"\"", 39}, {"~", 50}}) {
        for (std::string host : {"normal", "rejected", "ghostty"}) {
            auto [c, h] = fresh();
            h->rejectReplacement = host == "rejected";
            if (host == "ghostty") { h->unreadable = true; h->frozenSelection = true; }
            typeKeys("dkssud", c, h);
            press(c, h, mark.c_str(), code, shift);
            check(!shiftSpace(c, h, 0.1), "rollover_mark_passes_space_" + mark + "_" + host);
            check(h->text() == T("안녕" + mark + " "), "rollover_mark_space_" + mark + "_" + host);
            check(!lastEnglish(c) && !conv(c), "rollover_mark_no_state_" + mark + "_" + host);
            typeKeys("so", c, h); press(c, h, " ", 49);
            check(h->text() == T("안녕" + mark + " 내 "), "rollover_mark_next_word_korean_" + mark + "_" + host);
            result("rollover_mark_" + mark + "_" + host, c, h);
        }
    }
    for (auto [keys, shown] : std::vector<std::pair<std::string, std::string>>{{"apple", "apple"}, {"tkrhk", "사과"}}) {
        auto [c, h] = fresh();
        typeKeys(keys.c_str(), c, h); press(c, h, "?", 44, shift);
        check(!shiftSpace(c, h, 0.1) && h->text() == T(shown + "? "), "rollover_after_word_" + keys);
        check(RecentReverts::load(probeDefaults).entries().empty(), "rollover_after_word_no_record_" + keys);
        result("rollover_after_word_" + keys, c, h);
    }
    {
        auto [c, h] = fresh();
        typeKeys("dkssud", c, h); press(c, h, "?", 44, shift);
        check(shiftSpace(c, h, 0.5) && h->text() == T("dkssud?"), "rollover_mark_late_converts");
        result("rollover_mark_late", c, h);
    }
    {
        auto [c, h] = fresh();
        typeKeys("apple", c, h); press(c, h, " ", 49);
        check(shiftSpace(c, h, 0.05) && h->text() == T("메ㅔㅣㄷ "), "rollover_saved_pair_still_reverts");
        result("rollover_saved_pair", c, h);
    }
    for (RevertKey key : {RevertKey(RevertKey::optionShiftSpace), RevertKey(RevertKey::controlShiftSpace)}) {
        auto [c, h] = fresh(key);
        const std::string raw = toUtf8(key.rawValue());
        typeKeys("dkssud", c, h); press(c, h, "?", 44, shift);
        check(press(c, h, " ", 49, key.requiredModifiers().rawValue, true, 0.1), "rollover_other_key_consumed_" + raw);
        check(h->text() == T("dkssud?"), "rollover_other_key_converts_" + raw);
        result("rollover_other_key_" + raw, c, h);
    }
    {
        auto [c, h] = fresh(RevertKey::optionSpace);
        typeKeys("dkssud", c, h); press(c, h, "?", 44, shift);
        check(!shiftSpace(c, h, 0.1) && h->text() == T("안녕? "), "rollover_option_key_shift_space_is_space");
        check(press(c, h, " ", 49, option, true, 0.05) && h->text() == T("dkssud? "), "rollover_option_key_converts");
        result("rollover_option_key", c, h);
    }

    // F-9: 보안 입력 갈래 — 시험이 정한 값으로 돈다.
    {
        auto [c, h] = fresh(); secureInput = true;
        typeKeys("dkssud", c, h); press(c, h, " ", 49);
        check(h->text() == T("dkssud ") && h->marked().location == NF, "secure_on_passes_plain_keys");
        check(!conv(c) && !lastEnglish(c), "secure_on_no_conversion_state");
        check(!shiftSpace(c, h) && h->text() == T("dkssud  "), "secure_on_shortcut_passes");
        result("secure_on", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("dks", c, h);
        secureInput = true;
        check(!press(c, h, "s", 1), "secure_mid_composition_passes_key");
        check(h->text() == T("안s") && h->marked().location == NF, "secure_mid_composition_commits_visible");
        typeKeys("ud", c, h); press(c, h, " ", 49);
        check(h->text() == T("안sud "), "secure_mid_composition_rest_plain");
        result("secure_mid_composition", c, h);
    }
    for (std::string path : {"backspace", "jamo", "preview"}) {
        auto [c, h] = fresh();
        probeDefaults.set(AnyValue::strings(StrList{U"local.other.app"}), AutoConvertPolicy::disabledAppsKey());
        typeKeys(path == "preview" ? "githubdp" : "dks", c, h);
        const U16 shown = h->text();
        ProbeClient* hh = h;
        h->onBundleIdentifier = [hh] { hh->onBundleIdentifier = nullptr; secureInput = true; };
        bool handled;
        if (path == "backspace") handled = press(c, h, "\x7f", 51, 0, false);
        else if (path == "jamo") handled = press(c, h, "s", 1);
        else handled = shiftSpace(c, h);
        check(!handled, "secure_inside_" + path + "_passes_key");
        const U16 expected = path == "backspace" ? shown : path == "jamo" ? shown + T("s") : shown + T(" ");
        check(h->text() == expected && h->marked().location == NF, "secure_inside_" + path + "_commits_visible");
        check(!c->probeComposer().hasPendingComposition(), "secure_inside_" + path + "_no_composition");
        result("secure_inside_" + path, c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, "사과 "); h->delayReplacementReadback = true;
        (void)shiftSpace(c, h);
        check(h->text() == T("apple "), "secure_deferred_precondition");
        ProbeClient* hh = h;
        h->beforeSubstring = [hh] { hh->beforeSubstring = nullptr; secureInput = true; };
        (void)shiftSpace(c, h);
        check(h->text() == T("apple ") && !conv(c), "secure_deferred_not_confirmed");
        result("secure_deferred", c, h);
    }

    // C-3: 수동 변환·되돌리기·슬래시·조합 중 등록 낱말 경로에서 호스트를 읽거나 바꾸기 직전에 보안 입력을 다시 본다.
    for (std::string stage : {"selection", "substring"}) {
        for (std::string path : {"manual", "pair", "pending"}) {
            auto [c, h] = fresh();
            if (path == "manual") h->setField(0, "안녕 ");
            else if (path == "pair") { typeKeys("apple", c, h); press(c, h, " ", 49); }
            else typeOriginal(c, h);
            const U16 before = h->text();
            int writes = 0;
            h->readLengths.clear();
            ProbeClient* hh = h;
            std::function<void()> flip = [hh] { hh->beforeSelection = nullptr; hh->beforeSubstring = nullptr; secureInput = true; };
            if (stage == "selection") h->beforeSelection = flip; else h->beforeSubstring = flip;
            h->afterInsert = [&writes] { writes += 1; }; h->afterMark = [&writes] { writes += 1; };
            (void)shiftSpace(c, h);
            check(writes == 0 && h->text() == before, "secure_recheck_no_write_" + path + "_" + stage);
            check(h->readLengths.size() == (stage == "selection" ? 0u : 1u), "secure_recheck_stops_reading_" + path + "_" + stage);
            check(!conv(c) && !lastEnglish(c), "secure_recheck_no_state_" + path + "_" + stage);
            h->afterInsert = nullptr; h->afterMark = nullptr;
            result("secure_recheck_" + path + "_" + stage, c, h);
        }
    }
    {
        auto [c, h] = fresh();
        press(c, h, "/", 44); press(c, h, "h", 4);
        h->readLengths.clear();
        ProbeClient* hh = h;
        h->beforeSelection = [hh] { hh->beforeSelection = nullptr; secureInput = true; };
        check(!press(c, h, "i", 34), "secure_slash_passes_key");
        check(h->text() == T("/hi") && h->readLengths.empty() && !c->probeSlashActive(), "secure_slash_stops");
        result("secure_slash", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("rk", c, h);
        const int reads = h->selectionReads;
        ProbeClient* hh = h;
        h->afterInsert = [hh] { hh->afterInsert = nullptr; secureInput = true; };
        check(!press(c, h, "/", 44), "secure_slash_begin_passes_key");
        check(h->text() == T("가/") && !c->probeSlashActive() && h->selectionReads == reads, "secure_slash_begin_stops");
        result("secure_slash_begin", c, h);
    }

    // F-3: 호스트가 알려 주지 않는 커서 이동(마우스 클릭) 뒤에는 앞 낱말의 영어 문맥·숫자 기억을 다음 낱말에 쓰지 않는다.
    for (bool move : {false, true}) {
        {
            auto [c, h] = fresh(); h->setField(0, "가나다 \n");
            typeKeys("want", c, h); press(c, h, " ", 49);
            if (move) clickTo(h, 4);
            typeKeys("to", c, h); press(c, h, " ", 49);
            check(h->text() == (move ? T("가나다 to \nwant ") : T("가나다 \nwant to ")), "stale_context_english_untrusted_" + B(move));
            result("stale_context_english_untrusted_" + B(move), c, h);
        }
        if (!move) {
            auto [c, h] = fresh();
            typeKeys("want", c, h); press(c, h, " ", 49);
            InputController* cc = c; ProbeClient* hh = h;
            h->beforeSelection = [cc, hh] { hh->beforeSelection = nullptr; cc->commitComposition(hh); };
            typeKeys("to", c, h); press(c, h, " ", 49);
            check(!contains16(h->text(), T("t")) || hasSuffix16(h->text(), T("to ")), "caret_read_session_change_no_latin_leak " + U8(h->text()));
            check(hasPrefix16(h->text(), T("want ")), "caret_read_session_change_keeps_prefix");
            result("caret_read_session_change", c, h);
        }
        {
            auto [c, h] = fresh(); h->setField(0, "가나다 \n");
            typeKeys("hi", c, h); press(c, h, " ", 49);
            typeKeys("want", c, h); press(c, h, " ", 49);
            if (move) clickTo(h, 4);
            typeKeys("to", c, h); press(c, h, " ", 49);
            check(h->text() == (move ? T("가나다 새 \nhi want ") : T("가나다 \nhi want to ")), "stale_context_english_" + B(move));
            result("stale_context_english_" + B(move), c, h);
        }
        {
            auto [c, h] = fresh(); h->setField(0, "가나다 \n");
            press(c, h, "3", 20); press(c, h, "5", 23);
            if (move) clickTo(h, 4);
            typeKeys("mm", c, h); press(c, h, " ", 49);
            check(h->text() == (move ? T("가나다 ㅡㅡ \n35") : T("가나다 \n35mm ")), "stale_context_digits_" + B(move));
            result("stale_context_digits_" + B(move), c, h);
        }
        {
            auto [c, h] = fresh(); h->setField(0, "가나다 \n");
            press(c, h, "3", 20); press(c, h, "5", 23); press(c, h, " ", 49);
            if (move) clickTo(h, 4);
            typeKeys("mm", c, h); press(c, h, " ", 49);
            check(h->text() == (move ? T("가나다 ㅡㅡ \n35 ") : T("가나다 \n35 mm ")), "stale_context_quantity_" + B(move));
            result("stale_context_quantity_" + B(move), c, h);
        }
    }
    {
        auto [c, h] = fresh(); h->lateSelectionAfterInsert = true;
        typeKeys("want", c, h); press(c, h, " ", 49);
        typeKeys("to", c, h); press(c, h, " ", 49);
        check(h->text() == T("want to "), "stale_context_late_caret_keeps_context");
        result("stale_context_late_caret", c, h);
    }
    {
        auto [c, h] = fresh(); h->frozenSelection = true; h->unreadable = true;
        typeKeys("want", c, h); press(c, h, " ", 49); typeKeys("to", c, h); press(c, h, " ", 49);
        press(c, h, "1", 18); press(c, h, "0", 29); typeKeys("kg", c, h); press(c, h, " ", 49);
        check(h->text() == T("want to 10kg "), "stale_context_frozen_keeps");
        result("stale_context_frozen", c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, "가나다 \n"); h->reportMissingSelectionRange = true;
        typeKeys("want", c, h); press(c, h, " ", 49);
        clickTo(h, 4);
        typeKeys("to", c, h); press(c, h, " ", 49);
        check(h->text() == T("가나다 to \nwant "), "stale_context_unknown_caret_unchanged");
        result("stale_context_unknown_caret", c, h);
    }

    // F-6: 숫자·글자에 붙여 친 낱말도 변환 직후 Shift+Space로 되돌린다.
    for (std::string script : {"dkssud1apple ", "qjwjs2beta ", "10apple ", "apple "}) {
        auto [c, h] = fresh();
        typeMixed(script, c, h);
        auto pair = conv(c);
        if (!pair) { check(false, "glued_pair_exists_" + script); continue; }
        const U16 converted = h->text();
        const U16 english = toUtf16(pair->english);
        const U16 reverted = converted.substr(0, converted.size() - std::min(converted.size(), english.size() + 1)) + toUtf16(pair->hangul) + T(" ");
        check(hasSuffix16(converted, english + T(" ")), "glued_precondition_" + script);
        for (const U16& expected : {reverted, converted, reverted}) check(shiftSpace(c, h) && h->text() == expected, "glued_roundtrip_" + script);
        result("glued_roundtrip_" + script, c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, "API");
        typeKeys("apple", c, h); press(c, h, " ", 49);
        check(h->text() == T("APIapple "), "glued_letters_precondition");
        check(shiftSpace(c, h) && h->text() == T("API메ㅔㅣㄷ "), "glued_letters_reverts_only_word");
        check(shiftSpace(c, h) && h->text() == T("APIapple "), "glued_letters_redo");
        result("glued_letters", c, h);
    }
    {
        auto [c, h] = fresh();
        typeMixed("dkssud1apple ", c, h);
        h->text() = T("x pineapple ") + h->text(); clickTo(h, 12);
        (void)shiftSpace(c, h);
        check(!hasPrefix16(h->text(), T("x pine메ㅔㅣㄷ")), "glued_moved_caret_keeps_left_boundary");
        result("glued_moved_caret", c, h);
    }

    // F-7: 숫자 뒤 낱말을 Backspace로 고친 뒤 Space — 화면에 보이던 한글 그대로 확정한다.
    for (auto [script, shown] : std::vector<std::pair<std::string, std::string>>{
             {"6gksrmfk⌫", "6한그ㄹ"}, {"3rksk⌫", "3가ㄴ"}, {"1rs⌫k", "1ㄱㅏ"}, {"gksrmfk⌫", "한그ㄹ"}, {"rksk⌫", "가ㄴ"}, {"rs⌫k", "ㄱㅏ"}}) {
        auto [c, h] = fresh();
        typeMixed(script, c, h);
        check(h->text() == T(shown), "digit_backspace_shown_" + script);
        press(c, h, " ", 49);
        check(h->text() == T(shown + " "), "digit_backspace_commits_shown_" + script);
        result("digit_backspace_" + script, c, h);
    }

    // F-4: 슬래시 영어 중 커서가 슬래시 낱말을 떠난 것이 읽은 값으로 분명하면 그 키부터 한글이다.
    {
        auto [c, h] = fresh(); h->setField(0, "첫 줄\n");
        press(c, h, "/", 44); typeKeys("usr", c, h);
        check(h->text() == T("첫 줄\n/usr") && c->probeSlashActive(), "slash_moved_precondition");
        (void)press(c, h, "\uf700", 126, function | numericPad, false);
        clickTo(h, 0);
        check(press(c, h, "r", 15), "slash_moved_before_composes");
        check(h->text() == T("ㄱ첫 줄\n/usr") && !c->probeSlashActive(), "slash_moved_before_korean");
        result("slash_moved_before", c, h);
    }
    {
        auto [c, h] = fresh();
        press(c, h, "/", 44); typeKeys("usr", c, h);
        h->text() = T("/usr\n둘째 줄 "); moveCaretToEnd(h);
        typeKeys("dkssud", c, h);
        check(h->text() == T("/usr\n둘째 줄 안녕") && !c->probeSlashActive(), "slash_moved_after_korean");
        result("slash_moved_after", c, h);
    }
    {
        auto [c, h] = fresh();
        press(c, h, "/", 44); typeKeys("usr", c, h);
        (void)press(c, h, "\uf702", 123, function | numericPad, false); clickTo(h, 3);
        check(!press(c, h, "x", 7) && h->text() == T("/usxr") && c->probeSlashActive(), "slash_edit_inside_stays_english");
        result("slash_edit_inside", c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, "첫 줄\n"); h->unreadable = true;
        press(c, h, "/", 44); typeKeys("usr", c, h);
        clickTo(h, 0);
        check(!press(c, h, "r", 15) && c->probeSlashActive(), "slash_unreadable_stays_english");
        result("slash_unreadable_move", c, h);
    }

    // F-5: 확정 직후 커서를 늦게 주는 호스트에서 길이가 바뀌는 변환 바로 뒤의 슬래시도 영어가 이어진다.
    for (bool late : {false, true}) {
        auto [c, h] = fresh(); h->lateSelectionAfterInsert = late;
        typeKeys("and", c, h); press(c, h, "/", 44); typeKeys("or", c, h);
        check(h->text() == T("and/or") && c->probeSlashActive(), "slash_after_length_change_" + B(late));
        result("slash_after_length_change_" + B(late), c, h);
    }
}
