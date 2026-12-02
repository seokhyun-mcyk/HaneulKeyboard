// InputControllerSessionTests.swift runScenarios() (223~722행) 이식.
static void hostDelete(InputController* c, ProbeClient* h, bool forward = false) {
    bool handled = press(c, h, forward ? T("\uf728") : T("\x7f"), forward ? 117 : 51, 0, false);
    check(!handled, "slash_delete_is_forwarded");
    if (handled) return;
    NSRange selected = h->selection();
    NSRange range = selected.length > 0 ? selected : NSRange{forward ? selected.location : selected.location - 1, 1};
    h->insert16(U16(), range);
}

static void runScenarios() {
    check(PhoneticDictionary::bundled().english(K("사과")) == std::optional<Str>(U"apple"), "bundled_dictionary_available");
    for (uint64_t extras : {uint64_t(0), capsLock}) {
        for (const char* keys : {"spark", "Spark"}) {
            for (const char* prefix : {"", "앞말 😀 "}) {
                auto [c, h] = fresh();
                h->setField(0, prefix);
                typeKeys(keys, c, h, extras);
                check(h->text() == T(prefix) + T("넴가"), "spark_composition_before_boundary");
                press(c, h, " ", 49, extras);
                check(h->text() == T(prefix) + T(keys) + T(" "), "spark_space_converts");
                check(convHangul(c, "넴가"), "spark_original_pair");
                check(convEnglish(c, keys), "spark_english_pair");
                shortcut(c, h, RevertKey::shiftSpace, extras);
                check(h->text() == T(prefix) + T("넴가 "), "spark_undo_preserves_surroundings");
                shortcut(c, h, RevertKey::shiftSpace, extras);
                check(h->text() == T(prefix) + T(keys) + T(" "), "spark_redo_preserves_surroundings");
                result("spark_saved_pair_" + std::string(keys) + "_" + num(extras) + "_" + num(chars(T(prefix))), c, h);
            }
        }
    }
    for (std::string policy : {"global_off", "app_off", "block_english", "block_hangul"}) {
        auto [c, h] = fresh();
        if (policy == "global_off") probeDefaults.set(AnyValue(false), U"haneul.autoEnglishEnabled");
        else if (policy == "app_off") probeDefaults.set(AnyValue::strings({U"local.haneul.controller-session-tests"}), AutoConvertPolicy::disabledAppsKey());
        else if (policy == "block_english") probeDefaults.set(AnyValue::strings({U"spark"}), PersonalDictionary::Keys::block());
        else probeDefaults.set(AnyValue::strings({K("넴가")}), PersonalDictionary::Keys::block());
        typeKeys("spark", c, h);
        press(c, h, " ", 49);
        check(h->text() == T("넴가 "), "spark_policy_keeps_original_" + policy);
        check(!conv(c), "spark_policy_has_no_conversion_" + policy);
        result("spark_" + policy, c, h);
    }
    for (uint64_t flags : {command, control, option, function}) {
        auto [c, h] = fresh();
        h->setField(0, "keep selected text");
        NSRange selection{5, 8};
        h->selection() = selection;
        check(!press(c, h, "c", 8, flags, false), "empty_modifier_passes_through");
        check(h->text() == T("keep selected text"), "empty_modifier_preserves_text");
        check(h->selection() == selection, "empty_modifier_preserves_selection");
        result("empty_modifier_" + num(flags), c, h);
    }
    for (bool committed : {false, true}) {
        for (const RevertKey& key : RevertKey::allCases()) {
            for (uint64_t extras : {uint64_t(0), capsLock, function, capsLock | function}) {
                auto [c, h] = fresh(key);
                convert(c, h, committed, key, extras);
                for (const char* target : {"사과", "apple", "사과"}) {
                    shortcut(c, h, key, extras);
                    check(h->text() == T(target) + T(committed ? " " : ""), "normal_roundtrip");
                    check(origin(c) == Origin::phonetic, "normal_origin");
                }
                result("normal_" + B(committed) + "_" + U8(key.rawValue()) + "_" + num(extras), c, h);
            }
        }
    }
    for (bool preserveCaret : {false, true}) {
        for (const char* prefix : {"", "앞말 ", "😀 "}) {
            for (const char* suffix : {"", " ", ", ", "'", "’"}) {
                auto [c, h] = fresh();
                h->text() = T(prefix) + T("사과") + T(suffix);
                h->selection() = NSRange{(long long)h->text().size(), 0};
                h->delayReplacementReadback = true; h->preserveTrailingCaret = preserveCaret;
                shortcut(c, h);
                check(h->text() == T(prefix) + T("apple") + T(suffix), "delayed_first_surface");
                check(!conv(c), "delayed_not_prematurely_confirmed");
                check(!lastEnglish(c), "delayed_no_premature_context");
                for (const char* target : {"사과", "apple", "사과"}) {
                    shortcut(c, h);
                    check(h->text() == T(prefix) + T(target) + T(suffix), "delayed_original_roundtrip");
                    check(origin(c) == Origin::phonetic, "delayed_phonetic_origin");
                }
                result("delayed_readback_" + B(preserveCaret) + "_" + num(chars(T(prefix))) + "_" + num(chars(T(suffix))), c, h);
            }
        }
    }
    for (const Str& original : {K("키보드"), K("zlqhem"), K("밀가루"), nfd(K("키보드"))}) {
        auto [c, h] = fresh(); h->setField(0, T("😀 ") + toUtf16(original) + T(" "));
        h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
        auto expected = *ManualToggle::resolve(original, true, true);
        shortcut(c, h);
        check(h->text() == T("😀 ") + toUtf16(expected.text) + T(" "), "delayed_alias_surface");
        shortcut(c, h);
        check(h->text() == T("😀 ") + toUtf16(original) + T(" "), "delayed_exact_original_and_phrase");
        check(origin(c) == expected.origin, "delayed_original_origin");
        result("delayed_alias_" + U8(original), c, h);
    }
    {
        auto [c, h] = fresh(); h->reportMissingMarkedRange = true;
        typeOriginal(c, h); shortcut(c, h);
        check(h->text() == T("사과 "), "missing_mark_geometry_commits_only");
        h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
        shortcut(c, h); check(h->text() == T("apple "), "notion_sequence_converts");
        shortcut(c, h); check(h->text() == T("사과 "), "notion_sequence_restores");
        result("notion_sequence_missing_mark_then_delayed_readback", c, h);
    }
    for (std::string failure : {"unreadable", "short", "still_old", "selected", "marked", "moved", "rejected"}) {
        auto [c, h] = fresh(); h->setField(0, "사과 ");
        h->delayReplacementReadback = true; h->preserveTrailingCaret = true;
        if (failure == "rejected") h->rejectReplacement = true;
        shortcut(c, h);
        U16 expectedSurface = h->text();
        NSRange savedSelection = h->selection();
        h->unreadable = failure == "unreadable"; h->shortenRead = failure == "short";
        ProbeClient* hp = h;
        if (failure == "still_old") h->beforeSubstring = [hp] { hp->replacementReadSnapshot = T("사과 "); };
        if (failure == "selected") h->selection().length = 1;
        if (failure == "marked") h->marked() = NSRange{0, 5};
        if (failure == "moved") h->selection().location = 0;
        shortcut(c, h);
        check(h->text() == expectedSurface, "deferred_uncertain_does_not_replace_" + failure);
        check(!conv(c), "deferred_uncertain_not_confirmed_" + failure);
        check(!lastEnglish(c), "deferred_uncertain_no_context_" + failure);
        h->unreadable = false; h->shortenRead = false; h->beforeSubstring = nullptr;
        h->selection() = savedSelection; h->marked() = NSRange{NF, 0};
        if (failure == "selected" || failure == "marked" || failure == "moved") {
            shortcut(c, h); check(!contains16(h->text(), T("사과")), "deferred_mismatch_discards_" + failure);
        } else if (failure != "rejected") {
            shortcut(c, h); check(h->text() == T("사과 "), "deferred_later_verified_restore_" + failure);
        } else {
            shortcut(c, h); check(h->text() == T("사과 "), "deferred_true_rejection_stays_unchanged");
        }
        result("deferred_uncertain_" + failure, c, h);
    }
    for (std::string boundary : {"commit", "activate", "deactivate", "new_proxy", "letter", "backspace", "arrow", "space", "other_shortcut"}) {
        auto [c, h] = fresh(); h->setField(0, "사과 "); h->delayReplacementReadback = true;
        shortcut(c, h);
        if (boundary == "commit") c->commitComposition(h);
        else if (boundary == "activate") c->activateServer(h);
        else if (boundary == "deactivate") { c->deactivateServer(h); c->activateServer(h); }
        else if (boundary == "letter") press(c, h, "s", 1);
        else if (boundary == "backspace") (void)press(c, h, "\x7f", 51, 0, false);
        else if (boundary == "arrow") (void)press(c, h, "", 123, function, false);
        else if (boundary == "space") press(c, h, " ", 49);
        else if (boundary == "other_shortcut") (void)press(c, h, "a", 0, command, false);
        ProbeClient* destination = boundary == "new_proxy" ? newClient() : h;
        destination->setField(1, "apple "); destination->active = 1;
        shortcut(c, destination);
        check(!contains16(destination->text(), T("사과")), "deferred_not_reused_after_" + boundary);
        result("deferred_boundary_" + boundary, c, destination);
    }
    for (std::string mutation : {"right_letter", "changed_suffix", "extra_suffix", "different_word", "same_session_key"}) {
        auto [c, h] = fresh(); h->setField(0, mutation == "right_letter" ? "사과" : "사과 ");
        h->delayReplacementReadback = true; shortcut(c, h);
        if (mutation == "right_letter") { h->text() = T("apples"); h->selection() = NSRange{5, 0}; }
        else if (mutation == "changed_suffix") { h->text() = T("apple,"); h->selection() = NSRange{5, 0}; }
        else if (mutation == "extra_suffix") { h->text() = T("apple  "); h->selection() = NSRange{7, 0}; }
        else if (mutation == "different_word") { h->text() = T("other "); h->selection() = NSRange{5, 0}; }
        else {
            InputController* cp = c; ProbeClient* hp = h;
            h->beforeSubstring = [cp, hp] { hp->beforeSubstring = nullptr; (void)press(cp, hp, "", 123, function, false); };
        }
        U16 before = h->text(); shortcut(c, h);
        check(h->text() == before, "deferred_invalid_surface_untouched_" + mutation);
        check(!conv(c), "deferred_invalid_surface_not_armed_" + mutation);
        result("deferred_invalid_" + mutation, c, h);
    }
    for (std::string nested : {"ordinary_key", "newer_candidate"}) {
        auto [c, h] = fresh(); h->setField(0, "사과 "); h->delayReplacementReadback = true;
        InputController* cp = c; ProbeClient* hp = h;
        h->afterInsert = [cp, hp, nested] {
            hp->afterInsert = nullptr;
            if (nested == "ordinary_key") (void)press(cp, hp, "", 123, function, false);
            else { hp->setField(0, "키보드 "); shortcut(cp, hp); }
        };
        shortcut(c, h);
        shortcut(c, h);
        if (nested == "ordinary_key") {
            check(h->text() == T("메ㅔㅣㄷ "), "creation_nested_key_does_not_rearm_old_candidate");
        } else {
            check(h->text() == T("키보드 "), "creation_nested_new_candidate_kept");
            check(convHangul(c, "키보드"), "creation_nested_new_origin_kept");
        }
        result("deferred_creation_nested_" + nested, c, h);
    }
    for (std::string rpc : {"selection", "substring"}) {
        auto [c, h] = fresh(); h->setField(0, "사과 "); h->delayReplacementReadback = true;
        shortcut(c, h);
        InputController* cp = c; ProbeClient* hp = h;
        auto nestedConversion = [cp, hp] {
            hp->beforeSelection = nullptr; hp->beforeSubstring = nullptr;
            cp->deactivateServer(hp); hp->setField(1, ""); hp->active = 1; cp->activateServer(hp);
            for (auto [t, code] : std::vector<std::pair<const char*, uint16_t>>{{"z", 6}, {"l", 37}, {"q", 12}, {"h", 4}, {"e", 14}, {"m", 46}}) press(cp, hp, t, code);
            shortcut(cp, hp);
        };
        if (rpc == "selection") h->beforeSelection = nestedConversion; else h->beforeSubstring = nestedConversion;
        shortcut(c, h);
        check(h->text() == T("keyboard"), "deferred_nested_new_surface_kept");
        check(convHangul(c, "키보드"), "deferred_nested_new_pair_kept");
        shortcut(c, h); check(h->text() == T("키보드"), "deferred_nested_new_roundtrip");
        result("deferred_nested_" + rpc, c, h);
    }
    for (std::string reentrancy : {"insert_first", "insert_reverse", "selection_reverse", "substring_reverse"}) {
        auto [c, h] = fresh();
        if (reentrancy != "insert_first") convert(c, h);
        InputController* cp = c; ProbeClient* hp = h;
        auto resetOnce = [cp, hp] {
            hp->afterInsert = nullptr; hp->beforeSelection = nullptr; hp->beforeSubstring = nullptr;
            cp->commitComposition(hp);
        };
        if (reentrancy.rfind("insert", 0) == 0) h->afterInsert = resetOnce;
        else if (reentrancy.rfind("selection", 0) == 0) h->beforeSelection = resetOnce;
        else h->beforeSubstring = resetOnce;
        if (reentrancy == "insert_first") typeOriginal(c, h);
        shortcut(c, h);
        check(!conv(c), "reentrant_callback_pair_not_rearmed_" + reentrancy);
        check(!lastEnglish(c), "reentrant_context_not_rearmed_" + reentrancy);
        result("artificial_reentrancy_" + reentrancy, c, h);
    }
    for (std::string stage : {"selection", "substring"}) {
        for (const char* value : {"apple", "hello"}) {
            for (std::string mode : {"pending", "committed", "stored"}) {
                auto [c, h] = fresh();
                if (mode == "stored") convert(c, h);
                else { typeOriginal(c, h); if (mode == "committed") press(c, h, " ", 49); }
                U16 source = h->text();
                InputController* cp = c; ProbeClient* hp = h;
                U16 v = T(value);
                auto changeField = [cp, hp, v] {
                    hp->beforeSelection = nullptr; hp->beforeSubstring = nullptr;
                    cp->deactivateServer(hp);
                    hp->setField(1, v); hp->active = 1;
                    cp->activateServer(hp);
                };
                if (stage == "selection") h->beforeSelection = changeField; else h->beforeSubstring = changeField;
                shortcut(c, h);
                check(h->text() == T(value), "changed_field_untouched_" + mode + "_" + stage);
                check(h->fields[0].text == source, "source_field_kept_" + mode + "_" + stage);
                check(!conv(c), "changed_field_no_stale_pair_" + mode + "_" + stage);
                result("changed_field_" + mode + "_" + stage + "_" + value, c, h);
            }
        }
    }
    for (std::string action : {"unreadable", "truncated", "replacement_rejected"}) {
        auto [c, h] = fresh(); convert(c, h);
        h->unreadable = action == "unreadable"; h->shortenRead = action == "truncated"; h->rejectReplacement = action == "replacement_rejected";
        shortcut(c, h);
        check(hasPrefix16(h->text(), T("apple")), "unsupported_host_does_not_inverse");
        check(conv(c).has_value(), "unsupported_host_keeps_pair");
        result(action, c, h);
    }
    for (std::string stage : {"preview_mark", "phonetic_insert"}) {
        auto [c, h] = fresh();
        if (stage == "preview_mark") {
            for (auto [t, code] : std::vector<std::pair<const char*, uint16_t>>{{"g", 5}, {"i", 34}, {"t", 17}, {"h", 4}, {"u", 32}, {"b", 11}, {"f", 3}, {"h", 4}}) press(c, h, t, code);
        } else typeOriginal(c, h);
        InputController* cp = c; ProbeClient* hp = h;
        auto convertInNewField = [cp, hp] {
            hp->afterInsert = nullptr; hp->afterMark = nullptr;
            cp->deactivateServer(hp);
            hp->setField(1, ""); hp->active = 1;
            cp->activateServer(hp);
            for (auto [t, code] : std::vector<std::pair<const char*, uint16_t>>{{"z", 6}, {"l", 37}, {"q", 12}, {"h", 4}, {"e", 14}, {"m", 46}}) press(cp, hp, t, code);
            shortcut(cp, hp);
        };
        if (stage == "preview_mark") h->afterMark = convertInNewField; else h->afterInsert = convertInNewField;
        shortcut(c, h);
        check(h->text() == T("keyboard"), "nested_new_field_text_kept_" + stage);
        check(convHangul(c, "키보드"), "nested_new_pair_kept_" + stage);
        check(origin(c) == Origin::phonetic, "nested_new_origin_kept_" + stage);
        shortcut(c, h);
        check(h->text() == T("키보드"), "nested_new_field_roundtrip_" + stage);
        result("nested_new_session_" + stage, c, h);
    }
    for (std::string scenario : {"begin_selection", "letter_selection", "backspace_selection", "space_selection",
                                 "letter_substring", "backspace_substring", "space_substring"}) {
        auto [c, h] = fresh();
        auto starts = [&](const char* p) { return scenario.rfind(p, 0) == 0; };
        auto ends = [&](const std::string& s) { return scenario.size() >= s.size() && scenario.compare(scenario.size() - s.size(), s.size(), s) == 0; };
        if (!starts("begin")) press(c, h, "/", 44);
        int callbackCount = 0;
        InputController* cp = c; ProbeClient* hp = h; int* cc = &callbackCount;
        auto endSession = [cp, hp, cc] {
            hp->beforeSelection = nullptr; hp->beforeSubstring = nullptr;
            *cc += 1;
            cp->commitComposition(hp);
        };
        if (ends("selection")) h->beforeSelection = endSession; else h->beforeSubstring = endSession;
        if (starts("backspace")) hostDelete(c, h);
        else {
            const char* text = starts("begin") ? "/" : starts("letter") ? "h" : " ";
            uint16_t code = starts("begin") ? 44 : starts("letter") ? 4 : 49;
            check(!press(c, h, text, code), "slash_session_change_forwards_" + scenario);
        }
        const char* expected = starts("begin") ? "/" : starts("letter") ? "/h" : starts("backspace") ? "" : "/ ";
        check(callbackCount == 1, "slash_session_callback_once_" + scenario);
        check(h->text() == T(expected), "slash_session_change_keeps_key_" + scenario);
        check(!c->probeSlashActive(), "slash_session_change_stays_ended_" + scenario);
        result("slash_session_callback_" + scenario, c, h);
    }
    for (const char* prefix : {"", "🙂"}) {
        for (std::string unavailable : {"readable", "substring", "selection"}) {
            auto [c, h] = fresh(); h->setField(0, prefix);
            h->unreadable = unavailable == "substring";
            h->reportMissingSelectionRange = unavailable == "selection";
            press(c, h, "/", 44);
            check(h->text() == T(prefix) + T("/") && c->probeSlashActive(), "immediate_slash_started_" + unavailable);
            hostDelete(c, h);
            check(h->text() == T(prefix) && !c->probeSlashActive(), "immediate_slash_delete_ends_" + unavailable);
            press(c, h, "h", 4);
            check(h->text() == T(prefix) + T("ㅗ"), "immediate_slash_delete_korean_" + unavailable);
            result("immediate_slash_delete_" + unavailable + "_" + B(std::string(prefix).empty()), c, h);
        }
    }
    for (std::string host : {"readable", "unreadable"}) {
        auto [c, h] = fresh(); h->unreadable = host == "unreadable";
        check(!press(c, h, "1", 18), "cli_digit_forwarded_" + host);
        check(h->text() == T("1") && h->marked().location == NF, "cli_digit_no_marked_" + host);
        press(c, h, "0", 29);
        for (auto [key, code] : std::vector<std::pair<const char*, uint16_t>>{{"k", 40}, {"g", 5}}) press(c, h, key, code);
        press(c, h, " ", 49);
        check(h->text() == T("10kg "), "cli_digit_quantity_still_converts_" + host);
        result("cli_digit_" + host, c, h);
    }
    for (const char* prefix : {"", "앞 "}) {
        for (std::string host : {"readable", "substring", "selection", "frozen"}) {
            auto [c, h] = fresh(); h->setField(0, prefix);
            h->unreadable = host != "readable";
            h->reportMissingSelectionRange = host == "selection";
            h->frozenSelection = host == "frozen";
            press(c, h, "/", 44);
            for (auto [letter, code] : std::vector<std::pair<const char*, uint16_t>>{{"a", 0}, {"b", 11}, {"c", 8}})
                check(!press(c, h, letter, code), "slash_delete_all_letter_forwarded_" + host);
            check(h->text() == T(prefix) + T("/abc") && c->probeSlashActive(), "slash_delete_all_typed_" + host);
            for (int i = 0; i < 3; ++i) hostDelete(c, h);
            check(h->text() == T(prefix) + T("/") && c->probeSlashActive(), "slash_delete_all_letters_keep_english_" + host);
            hostDelete(c, h);
            check(h->text() == T(prefix) && !c->probeSlashActive(), "slash_delete_all_slash_ends_" + host);
            press(c, h, "h", 4);
            check(h->text() == T(prefix) + T("ㅗ"), "slash_delete_all_then_korean_" + host);
            result("slash_delete_all_" + host + "_" + B(std::string(prefix).empty()), c, h);
        }
    }
    for (const char* prefix : {"", "앞🙂 "}) {
        for (bool readable : {false, true}) {
            auto [c, h] = fresh(); h->setField(0, prefix);
            press(c, h, "/", 44);
            h->reportMissingSelectionRange = true;
            h->unreadable = !readable;
            hostDelete(c, h);
            check(h->text() == T(prefix) && !c->probeSlashActive(), "slash_selection_disappears_delete_ends_" + B(readable));
            h->reportMissingSelectionRange = false;
            h->unreadable = false;
            press(c, h, "h", 4);
            check(h->text() == T(prefix) + T("ㅗ"), "slash_selection_disappears_korean_" + B(readable));
            result("slash_selection_disappears_" + B(readable) + "_" + B(std::string(prefix).empty()), c, h);
        }
    }
    for (auto [delimiter, key, flags] : std::vector<std::tuple<const char*, uint16_t, uint64_t>>{{")", 29, shift}, {"]", 30, 0}, {"}", 30, shift}}) {
        for (bool unavailable : {false, true}) {
            auto [c, h] = fresh(); h->unreadable = unavailable;
            press(c, h, "/", 44);
            check(!press(c, h, delimiter, key, flags), "slash_closing_delimiter_forwarded_once");
            check(h->text() == T("/") + T(delimiter) && !c->probeSlashActive(), "slash_closing_delimiter_ends_mode");
            press(c, h, "h", 4);
            check(h->text() == T("/") + T(delimiter) + T("ㅗ"), "slash_closing_delimiter_returns_to_korean");
            result("slash_closing_delimiter_" + std::string(delimiter) + "_" + B(unavailable), c, h);
        }
    }
    for (const char* prefix : {"", "🙂"}) {
        auto [c, h] = fresh(); h->setField(0, prefix);
        press(c, h, "/", 44); press(c, h, "h", 4);
        hostDelete(c, h);
        check(c->probeSlashActive() && h->text() == T(prefix) + T("/"), "slash_tail_delete_keeps_mode");
        hostDelete(c, h);
        check(!c->probeSlashActive() && h->text() == T(prefix), "slash_trigger_delete_ends_mode");
        press(c, h, "h", 4);
        check(h->text() == T(prefix) + T("ㅗ"), "slash_delete_returns_to_korean");
        result("slash_delete_utf16_" + B(std::string(prefix).empty()), c, h);
    }
    for (bool forward : {false, true}) {
        auto [c, h] = fresh(); press(c, h, "/", 44); press(c, h, "h", 4);
        h->selection() = NSRange{0, forward ? 0 : 2};
        hostDelete(c, h, forward);
        check(!c->probeSlashActive(), "slash_selected_or_forward_delete_ends_mode");
        press(c, h, "h", 4);
        check(hasPrefix16(h->text(), T("ㅗ")), "slash_selected_or_forward_delete_korean");
        result("slash_delete_selection_forward_" + B(forward), c, h);
    }
    const std::vector<std::pair<const char*, const char*>> attached = {
        {"github", "밖에"}, {"github", "뿐"}, {"github", "라도"}, {"github", "까지라도"},
        {"T800", "에"}, {"800T", "는"}, {"a24", "에서"}, {"a16z", "만"}, {"a7R", "로"}};
    for (auto [name, particle] : attached) {
        Str keys = K(name) + *ManualToggle::hangulToKeys(K(particle));
        Str original = *ManualToggle::keysToHangul(keys);
        for (const char* prefix : {"", "앞🙂 "}) {
            for (bool committed : {false, true}) {
                auto [c, h] = fresh(); h->setField(0, prefix);
                typeKeys(keys, c, h, capsLock);
                check(h->text() == T(prefix) + T(name) + T(particle), "attached_particle_preview_" + std::string(name) + "_" + particle);
                check(h->marked().location != NF, "attached_particle_still_composing");
                if (committed) press(c, h, " ", 49, capsLock);
                U16 trailing = committed ? T(" ") : U16();
                check(h->text() == T(prefix) + T(name) + T(particle) + trailing, "attached_particle_boundary_surface");
                for (const U16& expected : {toUtf16(original), T(name) + T(particle), toUtf16(original), T(name) + T(particle)}) {
                    shortcut(c, h, RevertKey::shiftSpace, capsLock);
                    check(h->text() == T(prefix) + expected + trailing, "attached_particle_original_roundtrip_" + std::string(name) + "_" + particle);
                }
                check(!lastEnglish(c), "attached_particle_does_not_start_english_context");
                press(c, h, " ", 49, capsLock);
                typeKeys("so", c, h, capsLock);
                press(c, h, " ", 49, capsLock);
                check(hasSuffix16(toUtf16(trimmingWhitespacesAndNewlines(fromUtf16(h->text()))), T(" 내")),
                      "attached_particle_next_korean_protected_" + std::string(name) + "_" + particle + "_" + B(std::string(prefix).empty()) + "_" + B(committed));
                check(!lastEnglish(c), "attached_particle_korean_context_after_next_word");
                result("attached_particle_" + std::string(name) + "_" + particle + "_" + B(std::string(prefix).empty()) + "_" + B(committed), c, h);
            }
        }
        for (std::string protection : {"global_off", "host_off", "prefix_block", "whole_block"}) {
            auto [c, h] = fresh();
            if (protection == "global_off") probeDefaults.set(AnyValue(false), U"haneul.autoEnglishEnabled");
            if (protection == "host_off") probeDefaults.set(AnyValue::strings({U"local.haneul.controller-session-tests"}), AutoConvertPolicy::disabledAppsKey());
            if (protection == "prefix_block" || protection == "whole_block") {
                Str blocked = protection == "prefix_block" ? lowercased(K(name)) : lowercased(keys);
                probeDefaults.set(AnyValue::strings({blocked}), PersonalDictionary::Keys::block());
            }
            typeKeys(keys, c, h);
            press(c, h, " ", 49);
            check(h->text() == toUtf16(original) + T(" "), "attached_particle_protection_" + protection + "_" + name + "_" + particle);
            result("attached_particle_protection_" + protection + "_" + name + "_" + particle, c, h);
        }
    }
    for (const char* quote : {"'", "’"}) {
        auto [c, h] = fresh(); press(c, h, quote, 39);
        for (auto [t, code] : std::vector<std::pair<const char*, uint16_t>>{{"g", 5}, {"i", 34}, {"t", 17}, {"h", 4}, {"u", 32}, {"b", 11}, {"f", 3}, {"h", 4}}) press(c, h, t, code);
        check(h->text() == T(quote) + T("github로"), "quoted_particle_preview");
        press(c, h, quote, 39);
        check(h->text() == T(quote) + T("github로") + T(quote), "closing_quote_keeps_particle_conversion");
        result("quoted_particle_" + B(std::string(quote) == "'"), c, h);
    }
    for (std::string action : {"same_field_commit", "new_field_same_proxy_commit", "new_proxy", "activate_same_proxy"}) {
        auto [c, h] = fresh();
        press(c, h, "/", 44); press(c, h, "h", 4);
        check(c->probeSlashActive(), "slash_active_before_boundary");
        ProbeClient* target = h;
        if (action == "same_field_commit") c->commitComposition(h);
        else if (action == "new_field_same_proxy_commit") { h->active = 1; c->commitComposition(h); }
        else if (action == "new_proxy") target = newClient();
        else c->activateServer(h);
        bool handled = press(c, target, "h", 4);
        check(handled && !c->probeSlashActive() && hasSuffix16(target->text(), T("ㅗ")), "slash_resets_" + action);
        result("slash_" + action, c, target);
    }
    for (auto [text, code, label] : std::vector<std::tuple<const char*, uint16_t, std::string>>{{"\r", 36, "enter"}, {"\t", 48, "tab"}, {"\x1b", 53, "escape"}}) {
        auto [c, h] = fresh();
        press(c, h, "/", 44); press(c, h, text, code);
        check(c->probeSlashActive() == (label != "enter"), "slash_special_key_alone_keeps_session");
        h->active = 1;
        c->commitComposition(h);
        check(!c->probeSlashActive(), "slash_later_commit_always_ends_session");
        check(press(c, h, "h", 4), "slash_after_special_key_other_field_is_korean");
        result("slash_" + label + "_then_other_field_commit", c, h);
    }
}
