// InputControllerSessionTests.swift runInputCoreReviewScenarios() (728~1103행) 이식.
static void runInputCoreReviewScenarios() {
    auto moveCaretToEnd = [](ProbeClient* h) { h->selection() = NSRange{(long long)h->text().size(), 0}; };
    auto recentReverts = []() -> int { return (int)RecentReverts::load(probeDefaults).entries().size(); };
    auto shift_ = [](InputController* c, ProbeClient* h) -> bool { return press(c, h, " ", 49, shift); };

    // F-1: 수정키 삭제로 시작 기호가 문서 끝에서 사라지면 읽기가 nil이다.
    for (uint64_t flags : {command, option}) {
        for (const char* prefix : {"", "앞 "}) {
            auto [c, h] = fresh(); h->setField(0, prefix);
            press(c, h, "/", 44); press(c, h, "h", 4); press(c, h, "i", 34);
            check(h->text() == T(prefix) + T("/hi") && c->probeSlashActive(), "slash_modified_delete_started");
            check(!press(c, h, "\x7f", 51, flags, false), "slash_modified_delete_forwarded");
            h->text() = T(prefix); moveCaretToEnd(h);
            check(press(c, h, "h", 4), "slash_modified_delete_next_key_composes");
            check(h->text() == T(prefix) + T("ㅗ") && !c->probeSlashActive(),
                  "slash_modified_delete_korean_" + num(flags) + "_" + B(std::string(prefix).empty()));
            result("slash_modified_delete_" + num(flags) + "_" + B(std::string(prefix).empty()), c, h);
        }
    }
    {
        auto [c, h] = fresh(); h->setField(0, "뒤"); h->selection() = NSRange{0, 0};
        press(c, h, "/", 44); press(c, h, "h", 4);
        (void)press(c, h, "\x7f", 51, option, false);
        h->text() = T("뒤"); h->selection() = NSRange{0, 0};
        check(press(c, h, "h", 4) && !c->probeSlashActive(), "slash_modified_delete_following_text_control");
        result("slash_modified_delete_following_text_control", c, h);
    }
    for (std::string host : {"unreadable", "frozen"}) {
        auto [c, h] = fresh(); h->unreadable = true; h->frozenSelection = host == "frozen";
        press(c, h, "/", 44); press(c, h, "h", 4);
        (void)press(c, h, "\x7f", 51, command, false);
        h->text() = U16(); h->selection() = NSRange{0, 0};
        check(!press(c, h, "h", 4) && c->probeSlashActive() && h->text() == T("h"), "slash_never_readable_stays_english_" + host);
        result("slash_never_readable_" + host, c, h);
    }

    // F-2: 교체 직후 읽기가 옛 글자여도(노션형) 되돌림은 화면에 반영된다.
    for (std::string host : {"immediate", "delayed", "rejected"}) {
        auto [c, h] = fresh();
        typeKeys("want", c, h); press(c, h, " ", 49);
        check(h->text() == T("want ") && lastEnglish(c) == K("want"), "auto_revert_precondition_" + host);
        h->delayReplacementReadback = host == "delayed"; h->rejectReplacement = host == "rejected";
        h->preserveTrailingCaret = true;
        check(shift_(c, h), "auto_revert_consumed_" + host);
        U16 surface = host == "rejected" ? T("want ") : T("ㅈ뭇 ");
        check(h->text() == surface, "auto_revert_surface_" + host);
        check(!lastEnglish(c), "auto_revert_cuts_english_context_" + host);
        check(convEnglish(c, "want"), "auto_revert_keeps_pair_" + host);
        typeKeys("to", c, h); press(c, h, " ", 49);
        check(h->text() == (host == "rejected" ? T("want to ") : surface + T("새 ")), "auto_revert_next_word_" + host);
        check(recentReverts() == (host == "rejected" ? 0 : 1), "auto_revert_recorded_" + host);
        result("auto_revert_" + host, c, h);
    }
    for (auto [first, second] : std::vector<std::pair<std::string, std::string>>{{"git", "is"}, {"cd", "ls"}}) {
        auto [c, h] = fresh(); h->rejectReplacement = true; h->preserveTrailingCaret = true;
        typeKeys(first.c_str(), c, h); press(c, h, " ", 49);
        (void)shift_(c, h);
        typeKeys(second.c_str(), c, h); press(c, h, " ", 49);
        check(h->text() == T(first + " " + second + " "), "auto_revert_rejected_context_free_" + first);
        result("auto_revert_rejected_context_free_" + first, c, h);
    }
    {
        auto [c, h] = fresh(); h->rejectReplacement = true; h->preserveTrailingCaret = true;
        typeKeys("want", c, h); press(c, h, " ", 49);
        for (int i = 0; i < 3; ++i) (void)shift_(c, h);
        typeKeys("to", c, h); press(c, h, " ", 49);
        check(h->text() == T("want to ") && recentReverts() == 0, "auto_revert_rejected_repeat");
        result("auto_revert_rejected_repeat", c, h);
    }
    {
        auto [c, h] = fresh(); h->rejectReplacement = true; h->preserveTrailingCaret = true;
        typeKeys("apple", c, h);
        check(press(c, h, "'", 39), "auto_revert_rejected_apostrophe_absorbed");
        press(c, h, " ", 49);
        check(convEnglish(c, "apple'") && !lastEnglish(c), "auto_revert_rejected_apostrophe_precondition");
        (void)shift_(c, h);
        typeKeys("t", c, h);
        check(!lastEnglish(c), "auto_revert_rejected_restores_previous_context_only");
        result("auto_revert_rejected_apostrophe", c, h);
    }
    {
        auto [c, h] = fresh(); h->rejectReplacement = true; h->preserveTrailingCaret = true;
        typeKeys("want", c, h); press(c, h, " ", 49);
        (void)shift_(c, h);
        h->unreadable = true;
        typeKeys("to", c, h); press(c, h, " ", 49);
        check(h->text() == T("want 새 "), "auto_revert_rejected_unknown_stays_cut");
        result("auto_revert_rejected_unknown", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("want", c, h); press(c, h, " ", 49);
        h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
        (void)shift_(c, h); (void)shift_(c, h);
        check(h->text() == T("want ") && recentReverts() == 1, "auto_revert_delayed_redo_surface");
        typeKeys("to", c, h); press(c, h, " ", 49);
        check(h->text() == T("want to "), "auto_revert_delayed_redo_restores_context");
        check(recentReverts() == 1, "auto_revert_delayed_redo_one_record");
        result("auto_revert_delayed_redo", c, h);
    }
    for (std::string boundary : {"commit", "deactivate", "new_proxy"}) {
        auto [c, h] = fresh(); typeKeys("want", c, h); press(c, h, " ", 49);
        h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
        (void)shift_(c, h);
        ProbeClient* next = h;
        if (boundary == "commit") c->commitComposition(h);
        else if (boundary == "deactivate") { c->deactivateServer(h); c->activateServer(h); }
        else next = newClient();
        typeKeys("t", c, next);
        check(recentReverts() == 0, "auto_revert_candidate_dropped_" + boundary);
        result("auto_revert_candidate_" + boundary, c, next);
    }
    {
        auto [c, h] = fresh(); typeKeys("want", c, h); press(c, h, " ", 49);
        h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
        (void)shift_(c, h);
        InputController* cc = c; ProbeClient* hh = h;
        h->beforeSubstring = [cc, hh] { hh->beforeSubstring = nullptr; cc->commitComposition(hh); };
        check(!press(c, h, "h", 4), "auto_revert_candidate_session_change_forwards_key");
        check(recentReverts() == 0, "auto_revert_candidate_session_change_no_record");
        result("auto_revert_candidate_session_change", c, h);
    }

    // F-3: 같은 줄의 공백·닫는 기호·따옴표만 건너뛴다.
    const std::vector<std::string> blocked = {"hello\n\n", "안녕\n", "안녕\r\n", "func foo() {\n    ", "안녕 🎬", "안녕 漢字", "résumé",
                                              "안녕(", "안녕[", "안녕{", "안녕:", "안녕\u3000"};
    for (size_t index = 0; index < blocked.size(); ++index) {
        const std::string& before = blocked[index];
        auto [c, h] = fresh(); h->setField(0, T(before));
        check(!shift_(c, h), "manual_skip_blocked_passes_key_" + num(index));
        check(h->text() == T(before + " "), "manual_skip_blocked_only_space_added_" + num(index));
        check(!conv(c), "manual_skip_blocked_no_pair_" + num(index));
        result("manual_skip_blocked_" + num(index), c, h);
    }

    // F-15: 건너뛸 수 있는 뒤 경계가 길어도 두 번째 입력으로 돌아온다.
    for (std::string prefix : {"", "앞말 ", "😀 "}) {
        for (std::string trailing : {std::string(" "), std::string("   "), std::string("    "), std::string("... "), std::string("!!! "),
                                     std::string(", "), std::string("\t\t\t\t"), std::string("\"')] "), std::string("’”"),
                                     std::string(40, ' '), std::string("\u00a0"), std::string("\u00a0\u00a0\u00a0\u00a0"), std::string(",\u00a0")}) {
            for (bool caret : {false, true}) {
                auto [c, h] = fresh(); h->setField(0, T(prefix + "안녕" + trailing)); h->preserveTrailingCaret = caret;
                const std::string tc = num(chars(T(trailing))), pc = num(chars(T(prefix)));
                const char* steps[] = {"dkssud", "안녕", "dkssud", "안녕"};
                for (int step = 0; step < 4; ++step) {
                    check(shift_(c, h), "manual_roundtrip_consumed_" + num(step) + "_" + tc + "_" + pc);
                    check(h->text() == T(prefix + steps[step] + trailing), "manual_roundtrip_surface_" + num(step) + "_" + tc + "_" + pc);
                }
                check(origin(c) == Origin::keyboard, "manual_roundtrip_origin");
                result("manual_roundtrip_" + pc + "_" + tc + "_" + B(caret), c, h);
            }
        }
    }
    {
        auto [c, h] = fresh(); typeKeys("apple", c, h); press(c, h, " ", 49);
        h->text() = T("apple\u00a0"); moveCaretToEnd(h);
        for (const char* expected : {"메ㅔㅣㄷ\u00a0", "apple\u00a0", "메ㅔㅣㄷ\u00a0"}) check(shift_(c, h) && h->text() == T(expected), "nbsp_pair_roundtrip");
        check(origin(c) == Origin::automatic, "nbsp_pair_keeps_saved_pair");
        result("nbsp_pair_roundtrip", c, h);
    }
    for (std::string prefix : {"", "앞말 "}) {
        for (std::string trailing : {"    ", "... ", "!!! "}) {
            auto [c, h] = fresh(); h->setField(0, T(prefix + "사과" + trailing));
            h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
            (void)shift_(c, h);
            check(h->text() == T(prefix + "apple" + trailing), "deferred_long_trailing_first");
            (void)shift_(c, h);
            const std::string pc = num(chars(T(prefix))), tc = num(chars(T(trailing)));
            check(h->text() == T(prefix + "사과" + trailing), "deferred_long_trailing_restores_" + pc + "_" + tc);
            result("deferred_long_trailing_" + pc + "_" + tc, c, h);
        }
    }
    {
        auto [c, h] = fresh(); h->setField(0, "앞말 ");
        typeOriginal(c, h); shortcut(c, h);
        check(h->text() == T("앞말 apple"), "pair_spaces_precondition");
        for (int i = 0; i < 4; ++i) press(c, h, " ", 49);
        check(shift_(c, h), "pair_spaces_consumed");
        check(h->text() == T("앞말 사과    "), "pair_spaces_restores_saved_original");
        result("pair_spaces_restore", c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, repeat16(T("앞"), 80) + T(" "));
        typeKeys("apple", c, h); press(c, h, " ", 49);
        h->readLengths.clear();
        check(shift_(c, h), "pair_read_narrow_consumed");
        check(hasSuffix16(h->text(), T(" 메ㅔㅣㄷ ")), "pair_read_narrow_surface");
        long long mx = 0; for (auto v : h->readLengths) mx = std::max(mx, v);
        check(mx <= 9, "pair_read_narrow_length");
        result("pair_read_narrow", c, h);
    }

    // F-16: 저장 쌍이 화면과 다르면 쌍을 버리고 수동 경로로 넘어간다.
    {
        auto [c, h] = fresh(); typeKeys("apple", c, h); press(c, h, " ", 49);
        h->text() = T("Apple "); moveCaretToEnd(h);
        check(shift_(c, h), "pair_mismatch_consumed");
        check(h->text() == T("메ㅔㅣㄷ "), "pair_mismatch_manual_surface");
        check(convEnglish(c, "Apple"), "pair_mismatch_new_pair");
        check(origin(c) == Origin::keyboard, "pair_mismatch_new_origin");
        (void)shift_(c, h);
        check(h->text() == T("Apple "), "pair_mismatch_roundtrip");
        result("pair_mismatch_case", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("apple", c, h); press(c, h, " ", 49);
        h->text() = T("apple 안녕 "); moveCaretToEnd(h);
        check(shift_(c, h), "pair_moved_consumed");
        check(h->text() == T("apple dkssud "), "pair_moved_only_new_word");
        result("pair_moved_word", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("apple", c, h); press(c, h, " ", 49);
        h->text() = T("apple 😀 "); moveCaretToEnd(h);
        check(!shift_(c, h), "pair_blocked_passes_key");
        check(h->text() == T("apple 😀  "), "pair_blocked_only_space_added");
        check(!conv(c) && !lastEnglish(c), "pair_blocked_clears_stale_state");
        result("pair_blocked", c, h);
    }
    {
        auto [c, h] = fresh(RevertKey::shiftSpace, false); typeKeys("apple", c, h); press(c, h, " ", 49);
        h->text() = T("Apple "); moveCaretToEnd(h);
        check(shift_(c, h) && h->text() == T("메ㅔㅣㄷ "), "pair_mismatch_legacy_off_still_toggles");
        result("pair_mismatch_legacy_off", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("apple", c, h); press(c, h, " ", 49);
        for (const char* expected : {"메ㅔㅣㄷ ", "apple ", "메ㅔㅣㄷ "}) check(shift_(c, h) && h->text() == T(expected), "pair_match_control");
        check(origin(c) == Origin::automatic, "pair_match_control_origin");
        result("pair_match_control", c, h);
    }

    // F-4: 글자를 넣는 왕복 중 세션 콜백이 재진입해도 같은 단어를 두 번 넣지 않는다.
    for (auto [scenario, keys, expected] : std::vector<std::tuple<std::string, const char*, const char*>>{
             {"active", "rk", "가 "}, {"passive", "rk", "가"}, {"deactivate", "rk", "가 "}, {"converted", "apple", "apple "},
             {"particle", "githubdp", "github에 "}, {"alphanumeric", "a24", "a24 "}, {"sent_digits", "10kg", "10kg "}}) {
        auto [c, h] = fresh();
        typeKeys(keys, c, h);
        InputController* cc = c; ProbeClient* hh = h; std::string sc = scenario;
        h->afterInsert = [cc, hh, sc] {
            hh->afterInsert = nullptr;
            if (sc == "deactivate") cc->deactivateServer(hh); else cc->commitComposition(hh);
        };
        if (scenario == "passive") (void)press(c, h, "a", 0, command, false);
        else press(c, h, " ", 49);
        check(h->text() == T(expected), "commit_reentrancy_once_" + scenario);
        check(!c->probeComposer().hasPendingComposition(), "commit_reentrancy_no_pending_" + scenario);
        result("commit_reentrancy_" + scenario, c, h);
    }
    {
        auto [c, h] = fresh();
        InputController* cc = c; ProbeClient* hh = h;
        for (int i = 0; i < 45; ++i) {
            h->afterInsert = [cc, hh] { hh->afterInsert = nullptr; cc->commitComposition(hh); };
            typeKeys("rk", c, h);
        }
        h->afterInsert = nullptr;
        check(h->text() == repeat16(T("가"), 45), "spill_reentrancy_once");
        result("spill_reentrancy", c, h);
    }
    {
        auto [c, h] = fresh(); typeKeys("rk", c, h); press(c, h, " ", 49);
        check(h->text() == T("가 "), "commit_no_reentrancy_control");
        result("commit_no_reentrancy_control", c, h);
    }

    // F-5: NSTextView는 길이 0 읽기에 nil을 준다.
    {
        auto [c, h] = fresh(); h->setField(0, "abc"); h->selection() = NSRange{0, 0};
        check(!shift_(c, h), "manual_doc_start_passes_key");
        check(h->text() == T(" abc"), "manual_doc_start_space");
        result("manual_doc_start", c, h);
    }
    {
        auto [c, h] = fresh();
        check(shift_(c, h) == h->nsTextView, "manual_empty_field_key");
        check(h->text() == (h->nsTextView ? T("") : T(" ")), "manual_empty_field_surface");
        result("manual_empty_field", c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, "재가 "); h->unreadable = true; h->frozenSelection = true;
        check(shift_(c, h) && h->text() == T("재가 "), "manual_ghostty_like_consumes_key");
        result("manual_ghostty_like", c, h);
    }

    // F-6: 쌍이 있는데 커서 위치를 모르면 키만 소비한다.
    {
        auto [c, h] = fresh(); typeKeys("apple", c, h); press(c, h, " ", 49);
        h->reportMissingSelectionRange = true;
        check(shift_(c, h), "pair_missing_selection_consumed");
        check(h->text() == T("apple "), "pair_missing_selection_no_space");
        check(conv(c).has_value(), "pair_missing_selection_keeps_pair");
        h->reportMissingSelectionRange = false;
        check(shift_(c, h) && h->text() == T("메ㅔㅣㄷ "), "pair_missing_selection_later_recovers");
        result("pair_missing_selection", c, h);
    }
    {
        auto [c, h] = fresh(); h->setField(0, "재가 "); h->reportMissingSelectionRange = true;
        check(!shift_(c, h) && h->text() == T("재가  "), "manual_missing_selection_control");
        result("manual_missing_selection_control", c, h);
    }

    // F-14 ④: 조합 중 Return·Tab·Esc는 조합을 활성 경계로 확정하고 키를 앱에 한 번 넘긴다.
    for (auto [text, code, flags, label] : std::vector<std::tuple<const char*, uint16_t, uint64_t, std::string>>{
             {"\r", 36, 0, "return"}, {"\r", 36, shift, "shift_return"}, {"\x03", 76, numericPad, "keypad_enter"},
             {"\t", 48, 0, "tab"}, {"\x1b", 53, 0, "escape"}}) {
        for (auto [keys, committed] : std::vector<std::pair<std::string, const char*>>{{"rk", "가"}, {"dkssud", "안녕"}, {"apple", "apple"}, {"githubdp", "github에"}}) {
            auto [c, h] = fresh(); typeKeys(keys.c_str(), c, h);
            check(h->marked().location != NF, "composing_key_precondition_" + label);
            check(!press(c, h, text, code, flags, false), "composing_key_forwarded_" + label + "_" + keys);
            check(h->text() == T(committed), "composing_key_commits_active_" + label + "_" + keys);
            check(h->marked().location == NF && !c->probeComposer().hasPendingComposition(), "composing_key_ends_composition_" + label + "_" + keys);
            check(!conv(c) && !lastEnglish(c), "composing_key_breaks_context_" + label + "_" + keys);
            typeKeys("to", c, h); press(c, h, " ", 49);
            check(h->text() == T(committed) + T("새 "), "composing_key_next_word_korean_" + label + "_" + keys);
            result("composing_key_" + label + "_" + keys, c, h);
        }
    }
    for (auto [text, code, flags, label] : std::vector<std::tuple<const char*, uint16_t, uint64_t, std::string>>{
             {"\r", 36, command, "cmd_return"}, {"\r", 36, option, "option_return"}, {"\t", 48, control, "ctrl_tab"}, {"\x1b", 53, command, "cmd_escape"}}) {
        auto [c, h] = fresh(); typeKeys("apple", c, h);
        check(!press(c, h, text, code, flags, false), "composing_shortcut_forwarded_" + label);
        check(h->text() == T("메ㅔㅣㄷ") && !c->probeComposer().hasPendingComposition(), "composing_shortcut_passive_" + label);
        result("composing_shortcut_" + label, c, h);
    }

    // 대문자가 두 글자가 되는 문자는 자모가 아니다 — 활성 경계로 넘긴다.
    {
        auto [c, h] = fresh(); typeKeys("rk", c, h);
        check(!press(c, h, "ß", 27, shift), "sharp_s_shift_forwarded");
        check(h->text() == T("가ß") && !c->probeComposer().hasPendingComposition(), "sharp_s_shift_boundary");
        result("sharp_s_shift", c, h);
    }

    // F-14 ④: 조합이 없으면 세션 콜백·단축키가 호스트의 선택 범위를 건드리지 않는다.
    for (std::string action : {"commit", "deactivate", "deactivate_activate", "cmd_backspace", "arrow"}) {
        auto [c, h] = fresh(); h->setField(0, "keep selected text");
        const NSRange selection{5, 8};
        h->selection() = selection;
        int hostWrites = 0;
        h->afterInsert = [&hostWrites] { hostWrites += 1; }; h->afterMark = [&hostWrites] { hostWrites += 1; };
        if (action == "commit") c->commitComposition(h);
        else if (action == "deactivate") c->deactivateServer(h);
        else if (action == "deactivate_activate") { c->deactivateServer(h); c->activateServer(h); }
        else if (action == "cmd_backspace") check(!press(c, h, "\x7f", 51, command, false), "selection_keep_forwarded_" + action);
        else check(!press(c, h, "\uf702", 123, function, false), "selection_keep_forwarded_" + action);
        check(h->text() == T("keep selected text") && h->selection().location == selection.location && h->selection().length == selection.length,
              "selection_keep_surface_" + action);
        check(hostWrites == 0, "selection_keep_no_host_write_" + action);
        h->afterInsert = nullptr; h->afterMark = nullptr;
        result("selection_keep_" + action, c, h);
    }
    for (std::string action : {"commit", "deactivate"}) {
        auto [c, h] = fresh(); h->setField(0, "앞 ");
        typeKeys("apple", c, h);
        if (action == "commit") c->commitComposition(h); else c->deactivateServer(h);
        check(h->text() == T("앞 메ㅔㅣㄷ") && h->marked().location == NF, "selection_commit_visible_" + action);
        check(h->selection().location == 6 && h->selection().length == 0, "selection_commit_caret_" + action);
        check(!c->probeComposer().hasPendingComposition(), "selection_commit_no_pending_" + action);
        result("selection_commit_" + action, c, h);
    }

    // F-12·F-13: 실제 키 분배로 확인한다.
    for (auto [keys, next, expected] : std::vector<std::tuple<std::string, const char*, const char*>>{{"rks", "k", "가나"}, {"rk", "s", "간"}}) {
        auto [c, h] = fresh(); typeKeys(keys.c_str(), c, h);
        check(press(c, h, "'", 39), "apostrophe_absorbed");
        check(press(c, h, "\x7f", 51, 0, false), "apostrophe_delete_absorbed");
        typeKeys(next, c, h);
        check(h->text() == T(expected), "apostrophe_delete_reopens_syllable_" + keys);
        result("apostrophe_delete_" + keys, c, h);
    }
    {
        auto [c, h] = fresh();
        for (int i = 0; i < 45; ++i) typeKeys("rk", c, h);
        while (c->probeComposer().hasPendingComposition()) (void)press(c, h, "\x7f", 51, 0, false);
        typeKeys("apple", c, h); press(c, h, " ", 49);
        check(hasSuffix16(h->text(), T("apple ")), "spill_deleted_next_word_converts");
        result("spill_deleted_next_word", c, h);
    }
}
