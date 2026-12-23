static void checkDirectPath(FakeBackend::Config config) {
    using namespace jacce;
    config.seed = false;
    config.cellular = true;
    config.pin = "392581";
    FakeBackend backend(config, {});
    shell::Options options;
    options.start_locked = options.auto_lock = false;
    shell::start(backend, nullptr, {}, options);
    auto& m = shell::model();
    m.settings.banners = false;
    shell::settingsChanged();
    auto back = [] { shell::back(); tick(); };
    auto badge = [](const char* title, const char* number) {
        auto* label = findLabel(lv_scr_act(), title);
        CHECK(label);
        auto* count = findLabel(lv_obj_get_parent(label), number);
        CHECK(count && lv_obj_is_visible(count));
    };

    // A summary and a failed fetch are never evidence that the thread was read.
    CHECK(backend.inject("lxmf", ""));
    auto& direct = m.conversations.back();
    direct.messages.back().text = "08:20";
    direct.messages.back().lxmf_preview = true;
    direct.history_loading = true;
    shell::openApp("lxmf"); tick();
    badge("Alice", "1");
    click("Alice"); tick();
    CHECK(findLabel(lv_scr_act(), "Loading messages...") && direct.unread == 1);
    CHECK(!findLabel(lv_scr_act(), "No messages yet."));
    back();
    direct.history_loading = false;
    direct.history_failed = true;
    click("Alice"); tick();
    CHECK(findLabel(lv_scr_act(), "History unavailable") && direct.unread == 1);
    CHECK(findLabel(lv_scr_act(), "Try again"));
    click("?");
    direct.history_failed = false;
    direct.messages.back().lxmf_preview = false;
    direct.messages.back().text = "08:20 - Porto";
    CHECK(backend.inject("lxmf", ""));
    direct.messages.back().text = "08:25";
    tick(); tick();
    CHECK(w::helpOpen() && direct.unread == 2);
    shell::key(LV_KEY_ESC); tick(); tick();
    CHECK(findLabel(lv_scr_act(), "08:20 - Porto") && direct.unread < 2);
    back();

    // The local phone history can be larger than one 30-row render window.
    const uint32_t id = backend.openConversation(model::Kind::Sms, "+390000000001", "Nora");
    auto& phone = *m.conversation(id);
    for (unsigned i = 0; i < 34; ++i) {
        model::Message msg;
        msg.id = 900 + i;
        msg.text = std::string("09:") + (i < 10 ? "0" : "") + std::to_string(i);
        msg.via = model::Via::Cellular;
        msg.time = shell::now() - 34 + i;
        phone.messages.push_back(msg);
        ++phone.unread;
    }
    shell::openApp("sms"); tick();
    badge("Nora", "34");
    click("Nora"); tick(); tick();
    CHECK(phone.unread < 34 && phone.unread >= 30);
    auto* first = findLabel(lv_scr_act(), "09:00");
    CHECK(first && lv_obj_is_visible(first));
    CHECK(!findLabel(lv_scr_act(), "09:33") && findLabel(lv_scr_act(), "Newer messages"));
    auto readDown = [](const char* text) {
        auto* label = findLabel(lv_scr_act(), text);
        CHECK(label);
        auto* list = lv_obj_get_parent(lv_obj_get_parent(lv_obj_get_parent(label)));
        for (int step = 0; step < 100 && lv_obj_get_scroll_bottom(list) > 1; ++step) {
            lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + 32, LV_ANIM_OFF);
            tick(); tick();
        }
    };
    readDown("09:00");
    CHECK(phone.unread == 4);
    click("Newer messages"); tick();
    CHECK(findLabel(lv_scr_act(), "Older messages") && findLabel(lv_scr_act(), "09:33"));
    readDown("09:33");
    CHECK(!phone.unread);
    click("Older messages"); tick();
    CHECK(findLabel(lv_scr_act(), "09:00"));
    auto* compose=findType(lv_scr_act(),&lv_textarea_class);
    CHECK(compose);
    auto* down=findLabel(lv_obj_get_parent(compose),LV_SYMBOL_DOWN);
    CHECK(down && lv_obj_is_visible(down));
    lv_event_send(lv_obj_get_parent(down),LV_EVENT_CLICKED,nullptr);
    tick();tick();
    auto* newest=findLabel(lv_scr_act(),"09:33");
    CHECK(newest && lv_obj_is_visible(newest));
    CHECK(!findLabel(lv_obj_get_parent(compose),LV_SYMBOL_DOWN));
    back();
    CHECK(!findLabel(lv_obj_get_parent(findLabel(lv_scr_act(), "Nora")), "34"));
    shell::stop();
}
