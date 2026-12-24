// Exercise session-local counts, actual wrapping and the viewport gates.
static void checkNearbyPath(FakeBackend::Config config) {
    using namespace jacce;
    config.seed = false;
    config.pin = "392581";
    config.cellular = true;
    FakeBackend backend(config, {});
    shell::Options options;
    options.start_locked = false;
    options.auto_lock = false;
    shell::start(backend, nullptr, {}, options);
    auto& m = shell::model();
    m.settings.bluetooth_on = m.settings.wifi_on = true;
    m.settings.banners = false;
    shell::settingsChanged();
    auto back = [] { shell::back(); tick(); };
    auto badge = [](const char* title, const char* number) {
        auto* label = findLabel(lv_scr_act(), title);
        CHECK(label);
        auto* cap = findLabel(lv_obj_get_parent(label), number);
        return cap && lv_obj_is_visible(cap);
    };
    auto wrapped = [](const std::string& value) {
        auto* text = findLabel(lv_scr_act(), value);
        CHECK(text && lv_label_get_long_mode(text) == LV_LABEL_LONG_WRAP);
        CHECK(lv_obj_get_height(text) > lv_font_get_line_height(theme::kFontBody) * 2);
        return text;
    };
    auto readToEnd = [](lv_obj_t* list) {
        for (int i = 0; i < 80 && lv_obj_get_scroll_bottom(list) > 0; ++i) {
            lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + 32, LV_ANIM_OFF);
            tick();
        }
        tick();
        CHECK(lv_obj_get_scroll_bottom(list) <= 0);
    };

    // A secure Bluetooth session survives changing apps. The menu must
    // refresh even when the first event arrives while it is already visible.
    shell::openApp("btchat"); tick();
    click("Bench peer"); click("Pair");
    CHECK(findLabel(lv_scr_act(), "No messages yet."));
    shell::openApp("contacts"); tick(); back();
    const std::string first = "BT received\nsecond line\nthird line";
    CHECK(backend.btReceive(first)); tick();
    CHECK(badge("Messaging", "1"));
    click("Messaging");
    CHECK(backend.btReceive("BT 2\nsecond line\nthird line"));
    CHECK(backend.btReceive("BT 3\nsecond line\nthird line"));
    CHECK(backend.btReceive("BT 4\nsecond line\nthird line")); tick();
    CHECK(badge("BT Chat", "4"));
    click("BT Chat"); tick();
    auto* text = wrapped(first);
    CHECK(lv_obj_is_visible(text));
    CHECK(hasLabelText(lv_scr_act(), TR("Unread")));
    snap("ux-bt-chat");
    readToEnd(lv_obj_get_parent(text));
    CHECK(!hasLabelText(lv_scr_act(), TR("Unread")));
    shell::openApp("contacts"); tick(); back();
    CHECK(!badge("Messaging", "4") && !badge("Messaging", "1"));
    click("Messaging"); click("BT Chat");
    click("?"); CHECK(w::helpOpen());
    CHECK(backend.btReceive("BT while reading help")); tick();
    CHECK(w::helpOpen() && !findLabel(lv_scr_act(), "BT while reading help"));
    shell::key(LV_KEY_ESC); tick(); tick();
    auto* last = findLabel(lv_scr_act(), "BT while reading help");
    CHECK(last);
    readToEnd(lv_obj_get_parent(last));
    CHECK(lv_obj_is_visible(last));
    back(); back(); // Disconnect, then return to Messaging.
    CHECK(!badge("BT Chat", "1"));

    click("ESP-NOW");
    fillField("32 hex digits", "0123456789abcdef0123456789abcdef");
    click("Join"); CHECK(backend.fakeEsp.active);
    fillField("Message", "draft to keep");
    const std::string espText = "ESP received\nsecond line\nthird line";
    auto& esp = backend.fakeEsp;
    esp.lines.push_back({"Device", espText, false, ++esp.revision});
    tick(); tick();
    CHECK(lv_obj_is_visible(wrapped(espText)));
    auto* draft = findField(lv_scr_act(), "Message");
    CHECK(draft && std::string(lv_textarea_get_text(draft)) == "draft to keep");
    snap("ux-esp-chat");
    back();CHECK(esp.active && !esp.lines.empty());
    shell::openApp("espnow");tick();
    CHECK(findLabel(lv_scr_act(),espText));
    CHECK(std::string(lv_textarea_get_text(findField(lv_scr_act(),"Message")))=="draft to keep");
    click("Encrypted room");
    CHECK(!esp.active && esp.lines.empty());
    back();back();

    // A data-only configuration suppresses alerts, not local history.
    m.settings.setLteMode(model::LteMode::Data);
    for (unsigned i = 0; i < 8; ++i) {
        model::CallLogEntry entry;
        entry.dir = model::CallDir::Missed;
        entry.number = "+39000000000" + std::to_string(i);
        entry.name = "Caller " + std::to_string(i);
        entry.time = backend.now() - 60 * i;
        m.call_log.push_back(entry);
    }
    shell::settingsChanged(); tick();
    CHECK(badge("Phone", "8"));
    click("Phone");
    CHECK(m.missedCalls() == 8 && findLabel(lv_scr_act(), "Voice and SMS off"));
    snap("ux-calls-count");
    click(std::string(TR("Recent")) + " 8");
    CHECK(m.call_log.front().seen && !m.call_log.back().seen);
    auto* hint = findLabel(lv_scr_act(), "Choose a number to put it on the keypad.");
    CHECK(hint);
    auto* list = lv_obj_get_parent(hint);
    snap("ux-calls");
    click("?"); CHECK(w::helpOpen());
    const auto remaining = m.missedCalls();
    lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + lv_obj_get_scroll_bottom(list), LV_ANIM_OFF);
    tick();
    CHECK(m.missedCalls() == remaining);
    shell::key(LV_KEY_ESC); tick();
    lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
    tick();
    readToEnd(list);
    CHECK(m.missedCalls() == 0);
    back(); back();
    CHECK(!badge("Phone", "8"));
    shell::stop();
}
