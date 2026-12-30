// Exercise the real LVGL forms and confirmation callbacks. FakeBackend only
// models the hardware boundary. Archive code is tested separately on the host.
static void checkBackup(FakeBackend::Config config) {
    using R = BackupResult;
    using M = jacce::model::Status::ModemRestore;
    config.pin = "835190";
    FakeBackend backend(config, {});
    shell::Options options;
    options.start_locked = options.auto_lock = false;
    shell::start(backend, nullptr, {}, options);
    tick();
    auto& m = shell::model();
    auto code = [](const char* name) {
        auto* field = findField(lv_scr_act(), name);
        CHECK(field && lv_textarea_get_password_mode(field));
        CHECK(lv_textarea_get_password_show_time(field) == 0);
        CHECK(lv_obj_has_flag(field, LV_OBJ_FLAG_USER_2));
        const char* hint = lv_textarea_get_placeholder_text(field);
        const auto* font = lv_obj_get_style_text_font(field, LV_PART_TEXTAREA_PLACEHOLDER);
        CHECK(lv_txt_get_width(hint, std::strlen(hint), font, 0, LV_TEXT_FLAG_NONE) <= lv_obj_get_content_width(field));
        return field;
    };
    auto checkResult = [&](R result) {
        tick(); tick();
        CHECK(backend.backupResult() == result);
        CHECK(findLabel(lv_scr_act(), backupMessage(result)));
    };
    auto confirm = [&](const char* current, const char* archive = nullptr) {
        fillField("Current code", current);
        if (archive) fillField("Backup code", archive);
        CHECK(!std::strstr(lv_label_get_text(lv_textarea_get_label(code("Current code"))), current));
        if (archive) CHECK(!std::strstr(lv_label_get_text(lv_textarea_get_label(code("Backup code"))), archive));
        click("Next");
        CHECK(w::modalOpen() && findLabel(lv_layer_top(), "Restart"));
        CHECK(!*lv_textarea_get_text(findField(lv_scr_act(), "Current code")));
        if (archive) {
            CHECK(!*lv_textarea_get_text(findField(lv_scr_act(), "Backup code")));
            CHECK(hasLabelText(lv_layer_top(), "/jacce") && hasLabelText(lv_layer_top(), "/Voice"));
            CHECK(hasLabelText(lv_layer_top(), "/.jacce051"));
            CHECK(hasLabelText(lv_layer_top(), "automatic call recording") ||
                  hasLabelText(lv_layer_top(), "registrazione automatica") ||
                  hasLabelText(lv_layer_top(), jacce::text::foldForFont("grabación automática")));
            CHECK(hasLabelText(lv_layer_top(),"network") || hasLabelText(lv_layer_top(),"rete") ||
                  hasLabelText(lv_layer_top(),"red"));
            for(const auto* item:{"SIM","APN","IPv4/IPv6","IMS"})
                CHECK(hasLabelText(lv_layer_top(), item));
        } else {
            const auto temp=jacce::text::foldForFont(TR("The modem may turn on briefly and connect to the network. No calls will be made."));
            const auto silent=jacce::text::foldForFont(TR("Radio silence keeps the modem off. Only verified settings can be saved."));
            CHECK(hasLabelText(lv_layer_top(),temp)==(!m.settings.radio_silence && !m.settings.modem_power));
            CHECK(hasLabelText(lv_layer_top(),silent)==m.settings.radio_silence);
        }
        auto* title=findLabel(lv_layer_top(), archive ? "Restore backup" : "Create backup");
        CHECK(title);
        auto* warning=lv_obj_get_child(lv_obj_get_parent(title),1);
        CHECK(warning && hasLabelText(warning, archive ? "IPv4/IPv6" : "/jacce.txt"));
        CHECK(lv_obj_get_scroll_bottom(warning)<=0);
        CHECK(lv_obj_is_visible(findLabel(lv_layer_top(), "Restart")));
        CHECK(lv_obj_is_visible(findLabel(lv_layer_top(), "Cancel")));
    };

    settingsRoot();
    click("Find"); fill("backup"); tick(); click("microSD backup");
    CHECK(findLabel(lv_scr_act(), "Restore backup"));
    CHECK(hasLabelText(lv_scr_act(), "/jacce.txt"));
    CHECK(std::strstr(backupMessage(R::Saved), "/jacce.txt"));
    CHECK(std::strstr(backupMessage(R::NoFile), "/jacce.txt") && std::strstr(backupMessage(R::NoFile), "/jacce.jbk"));
    click("?"); CHECK(w::helpOpen() && hasLabelText(lv_layer_top(), "/jacce.txt") && hasLabelText(lv_layer_top(), "/jacce.jbk")); click("Close");
    snap("backup-menu");
    // Radio changes are independent of the file result. No local modem or
    // subscriber values should be copied to the backup status or dialog.
    auto profile=[&](M phase,const char* message) {
        m.status.modem_restore=phase;
        tick();
        CHECK(backend.backupResult()==R::Idle);
        auto* label=findLabel(lv_scr_act(),message);
        if(!label) label=findLabel(lv_scr_act(),jacce::text::foldForFont(TR(message)));
        CHECK(label && lv_label_get_long_mode(label)==LV_LABEL_LONG_WRAP);
        CHECK(!hasLabelText(lv_scr_act(),"apn.secret") && !hasLabelText(lv_scr_act(),"123456789012345"));
        CHECK(bool(findLabel(lv_scr_act(),"Create backup"))==(phase!=M::Applying));
        CHECK(bool(findLabel(lv_scr_act(),"Restore backup"))==(phase!=M::Applying));
    };
    const auto previousApn=m.status.internet_apn,previousProvider=m.status.sim_provider;
    m.status.internet_apn="apn.secret";
    m.status.sim_provider="123456789012345";
    profile(M::Waiting,"Waiting for the modem and the original SIM.");
    m.status.internet_apn=previousApn;
    m.status.sim_provider=previousProvider;
    click("SIM");CHECK(findLabel(lv_scr_act(),"Modem diagnostics"));shell::back();tick();
    profile(M::Applying,"Applying modem profile…");
    profile(M::Applied,"Modem profile restored and verified.");
    profile(M::Unavailable,"This older backup has no modem profile.");
    profile(M::Mismatch,"Check IMS and network mode on the new modem.");
    click("Modem diagnostics");CHECK(findLabel(lv_scr_act(),"Internet APN"));shell::back();tick();
    profile(M::Failed,"Modem profile not applied. Restart the modem with the original SIM to retry.");
    snap("backup-modem-failed");
    profile(M::Incomplete,"Insert the original SIM to read the modem profile before backup.");
    click("Mobile network");CHECK(findLabel(lv_scr_act(),"Voice & data"));shell::back();tick();
    m.status.modem_restore=M::None;tick();
    CHECK(!findLabel(lv_scr_act(),"Mobile network") && findLabel(lv_scr_act(),"Create backup"));
    click("Restore backup"); confirm("835190", "835190"); click("Restart");
    CHECK(findLabel(lv_layer_top(), backupMessage(R::NoFile))); click("OK");
    shell::back(); tick();
    click("Create backup");
    CHECK(!findField(lv_scr_act(), "Backup code"));
    CHECK(!*lv_textarea_get_text(code("Current code")));
    fill("123"); click("Next");
    CHECK(findLabel(lv_layer_top(), "Code not accepted.")); click("OK");
    confirm("835190"); click("Cancel");
    CHECK(backend.backupResult() == R::Idle && !*lv_textarea_get_text(code("Current code")));
    confirm("987654"); click("Restart");
    CHECK(findLabel(lv_layer_top(), backupMessage(R::WrongCode))); click("OK");
    confirm("835190"); m.status.storage_ok = false; click("Restart");
    CHECK(findLabel(lv_layer_top(), backupMessage(R::NoCard))); click("OK");
    m.status.storage_ok = true;
    confirm("835190"); m.call.preparing = true; click("Restart");
    CHECK(findLabel(lv_layer_top(), backupMessage(R::Busy))); click("OK");
    m.call.preparing = false;
    confirm("835190"); m.status.battery_pct = 19; click("Restart");
    CHECK(findLabel(lv_layer_top(), backupMessage(R::LowBattery))); click("OK");
    m.status.battery_pct = 87;
    CHECK(backend.backupResult() == R::Idle);
    fillField("Current code","835190");
    m.status.modem_restore=M::Waiting;tick();
    CHECK(!std::strcmp(lv_textarea_get_text(code("Current code")),"835190"));
    m.status.modem_restore=M::None;

    m.settings.kbd_backlight = true;
    m.settings.gravity_lora = -15;
    m.settings.lora_ifac = {"ridge", "radio network"};
    m.settings.lora_tx_power_dbm = 12;
    m.settings.lora_external_antenna = true;
    CHECK(!m.conversations.empty() && !m.conversations.front().messages.empty());
    m.conversations.front().messages.front().text = "backup test";
    confirm("835190"); click("Restart");
    CHECK(backend.backupResult() == R::Pending && !findLabel(lv_scr_act(), "Create backup"));
    checkResult(R::Saved);
    CHECK(backend.changePasscode("835190", "new phrase"));
    m.settings.kbd_backlight = false;
    m.settings.gravity_lora = 0;
    m.settings.lora_ifac = {};
    m.settings.lora_tx_power_dbm = 2;
    m.settings.lora_external_antenna = false;
    m.conversations.clear();

    // A card removed during a second save must not replace the first copy.
    click("Create backup"); confirm("new phrase"); click("Restart");
    m.status.storage_ok = false;
    checkResult(R::NoCard);
    m.status.storage_ok = true;
    click("Restore backup");
    confirm("new phrase", "835190"); snap("backup-confirm"); click("Cancel");
    CHECK(!*lv_textarea_get_text(code("Backup code")));
    snap("backup-clear");
    confirm("835190", "835190"); click("Restart");
    CHECK(findLabel(lv_layer_top(), backupMessage(R::WrongCode))); click("OK");
    confirm("new phrase", "new phrase"); click("Restart");
    checkResult(R::InvalidArchive);
    CHECK(m.conversations.empty() && !m.settings.kbd_backlight && backend.unlock("new phrase"));

    click("Restore backup"); confirm("new phrase", "835190");
    shell::lock(); tick();
    CHECK(!shell::ownerUnlocked() && !w::modalOpen() && m.conversations.empty());
    dragUnlock(); fill("new phrase"); shell::key(LV_KEY_ENTER); tick();
    CHECK(shell::ownerUnlocked());
    shell::openApp("settings"); tick();
    CHECK(!*lv_textarea_get_text(code("Current code")) && !*lv_textarea_get_text(code("Backup code")));
    settingsRoot(); click("Security & privacy"); click("microSD backup"); click("Restore backup");
    snap("backup-restore");
    fillField("Current code", "new phrase");
    lv_group_focus_obj(code("Current code"));
    CHECK(shell::key(LV_KEY_ENTER)); tick();
    CHECK(w::focused() == code("Backup code") && !w::modalOpen());
    fillField("Backup code", "835190"); tick(); snap("backup-masked");
    CHECK(shell::key(LV_KEY_ENTER)); tick();
    CHECK(w::modalOpen()); click("Restart");
    checkResult(R::Restored);
    m.status.modem_restore=M::Waiting;tick();
    CHECK(findLabel(lv_scr_act(),backupMessage(R::Restored)) &&
          findLabel(lv_scr_act(),"Waiting for the modem and the original SIM."));
    snap("backup-modem-waiting");
    CHECK(!m.conversations.empty() && m.conversations.front().messages.front().text == "backup test");
    CHECK(m.settings.kbd_backlight && m.settings.gravity_lora == -15 && m.settings.lora_ifac.network == "ridge");
    CHECK(m.settings.lora_ifac.passphrase == "radio network" && m.settings.lora_tx_power_dbm == 12);
    CHECK(m.settings.lora_external_antenna && backend.unlock("835190") && !backend.unlock("new phrase"));
    // A temporary modem read is cancellable. Rebuilding the same page must
    // not cancel it, and an abandoned timer must not complete a later save.
    m.settings.modem_power=false;
    shell::settingsChanged(); tick();
    auto reading=[&] {
        CHECK(backend.backupResult()==R::ReadingModem && !m.settings.modem_power);
        CHECK(findLabel(lv_scr_act(),backupMessage(R::ReadingModem)));
        CHECK(!findLabel(lv_scr_act(),"Create backup") && !findLabel(lv_scr_act(),"Restore backup"));
        auto* button=findLabel(lv_scr_act(),"Cancel");
        CHECK(button && lv_obj_is_visible(button));
    };
    auto startRead=[&] {
        click("Create backup"); confirm("835190"); click("Restart"); reading();
    };
    startRead();
    m.status.modem_restore=M::Incomplete; tick(); reading();
    snap("backup-reading");
    click("Cancel");
    CHECK(backend.backupResult()==R::Idle && findLabel(lv_scr_act(),"Create backup"));
    startRead(); shell::back(); tick();
    CHECK(backend.backupResult()==R::Idle);
    click("microSD backup");
    startRead(); shell::lock(); tick();
    CHECK(!shell::ownerUnlocked() && backend.backupResult()==R::Idle);
    dragUnlock(); fill("835190"); shell::key(LV_KEY_ENTER); tick();
    CHECK(shell::ownerUnlocked());
    settingsRoot(); click("Security & privacy"); click("microSD backup");
    startRead();
    for (unsigned i=0;i<8;++i) tick();
    checkResult(R::ModemError);
    CHECK(!m.settings.modem_power && findLabel(lv_scr_act(),"Create backup"));
    m.settings.radio_silence=true;
    shell::settingsChanged(); tick();
    click("Create backup"); confirm("835190"); snap("backup-silent"); click("Restart");
    CHECK(findLabel(lv_layer_top(),backupMessage(R::ModemError))); click("OK");
    m.status.modem_restore=M::None;
    confirm("835190"); click("Restart");
    CHECK(backend.backupResult()==R::Pending);
    checkResult(R::Saved);
    CHECK(!m.settings.modem_power && m.settings.radio_silence);
    m.settings.radio_silence=false;
    shell::settingsChanged(); tick();
    click("Create backup"); confirm("835190"); snap("backup-power"); click("Restart"); reading();
    for (unsigned i=0;i<8;++i) tick();
    checkResult(R::Saved);
    CHECK(!m.settings.modem_power && !backend.savedSettings().modem_power);
    shell::stop();
    std::puts("microSD backup and restore UI, authentication, cancellation, lock and error checks passed");
}
