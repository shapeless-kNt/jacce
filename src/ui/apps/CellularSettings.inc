// SettingsApp pages. Keep service policy, access technology and network
// selection independent. Only read-back from the modem changes a checkmark.
    static std::string selectionLabel(const Status& st) {
        if (!st.operator_known) return TR("Unknown");
        if (!st.operator_manual) return TR("Automatic");
        std::string result=st.operator_plmn.empty() ? TR("Manual") : st.operator_plmn;
        const auto tech=modem::tools::accessLabel(std::to_string(st.operator_act));
        if (*tech) result+=" · "+std::string(tech);
        return result;
    }

    bool offerModemRetry(const Status& st) {
        if (!cfg().modemOn() || st.modem!=ModemState::Off || st.tool_busy) return false;
        w::label(body_,st.modem_voltage_alarm ?
            TR("Modem voltage alert. Check battery and power.") :
            TR("The modem is off. Your service settings are unchanged."),theme::kFontSmall);
        w::row(body_,TR("Restart modem"),"",LV_SYMBOL_REFRESH,[this] {
            w::confirm(TR("Restart modem"),TR("Check the battery and power first. Restart just the modem?"),
                TR("Restart"),[this] {
                    if (!isOpen() || !shell::ownerUnlocked() ||
                        (top().kind!=kOperators && top().kind!=kTechnology &&
                         top().kind!=kLte && top().kind!=kModem)) return;
                    if (!shell::backend().retryModem())
                        w::notice(TR("Unavailable"),TR("Check battery and power, then try again."));
                    else shell::toast(TR("Modem"),TR("Starting"));
                    invalidate();
                },TR("Cancel"));
        });
        return true;
    }

    void buildLte(lv_obj_t* pg) {
        const auto& st=shell::model().status;
        beginPage(pg,TR("Cellular"));
        lteModeOption();
        if (cfg().radio_silence)
            w::label(body_,TR("Radio silence is active. Change it in Connections."),theme::kFontSmall);
        else if (cfg().modemOn() && !offerModemRetry(st)) {
            auto network=modemText(st);
            if (cellular::serving(st) && !st.radio_tech.empty() && network.find(st.radio_tech)==std::string::npos)
                network+=" · "+st.radio_tech;
            if (st.onNetwork()) network+=" · "+cellular::signalStrength(st);
            w::label(body_,network,theme::kFontSmall);
        }
        if (cfg().lteMode()==LteMode::Data)
            w::label(body_,TR("Data only · Voice and SMS off"),theme::kFontSmall);
        sectionTitle(TR("Network"));
        if (cfg().modemOn() && cellular::offerRecovery(st))
            link(body_,TR("Network technology"),TR("Network recovery"),kTechnology);
        else link(body_,TR("Network technology"),cellular::technologyLabel(cellular::technology(st)),kTechnology);
        link(body_,TR("Network selection"),selectionLabel(st),kOperators);
        link(body_,"SIM",cellular::simState(st),kSim);
        sectionTitle(TR("Services"));
        link(body_,TR("Mobile data"),dataModeText(cfg().lteData()),kMobileData);
        link(body_,TR("Phone"),cfg().voiceOn() ? "" : TR("Off"),kPhoneSettings);
        sectionTitle(TR("Advanced"));
        link(body_,TR("Diagnostics"),"",kModemDiagnostics);
        link(body_,TR("Modem"),st.modem_model,kModem);
    }

    bool toolReady() {
        if (!isOpen() || !shell::ownerUnlocked()) return false;
        if (!cfg().modemOn() || cfg().radio_silence) {
            w::notice(TR("Cellular"),TR("Turn the modem on first."));
            return false;
        }
        if (shell::model().status.tool_busy) {
            w::notice(TR("Cellular"),TR("Waiting for modem"));
            return false;
        }
        return true;
    }

    bool submitTool(modem::SimAction action,const std::string& code={},const std::string& extra={}) {
        if (!toolReady()) return false;
        if (!shell::backend().simService(action,code,extra)) {
            w::notice(TR("Unavailable"),TR("Finish calls and modem operations, then retry."));
            return false;
        }
        invalidate();
        return true;
    }

    void toolFeedback(const Status& st) {
        if (!cfg().modemOn()) w::label(body_,TR("Turn the modem on first."),theme::kFontSmall);
        else if (st.tool_busy) w::label(body_,TR("Waiting for modem"),theme::kFontSmall);
        else if (st.tool_id && !st.tool_ok) {
            if (st.tool_id==12) {
                w::label(body_,cellular::scanFailure(st.tool_text),theme::kFontEmphasis);
                return;
            }
            w::label(body_,TR("Network change not confirmed. Refresh to check."),theme::kFontEmphasis);
            w::label(body_,jacce::text::sanitizeUntrusted(st.tool_text),theme::kFontSmall);
        } else if (st.tool_ok) w::label(body_,TR("Confirmed"),theme::kFontSmall);
    }

    bool networkBlocked(const Status& st, bool technology) {
        if (!cfg().modemOn()) {
            if (cfg().radio_silence)
                w::label(body_,TR("Radio silence is active. Change it in Connections."),theme::kFontSmall);
            else {
                toolFeedback(st);
                lteModeOption();
            }
        } else if (offerModemRetry(st)) return true;
        else if (st.tool_busy) {
            w::label(body_,st.tool_id==12 ? TR("Searching for networks…") : TR("Waiting for modem"),theme::kFontEmphasis);
        } else if (cellular::offerRecovery(st)) {
            if (technology) return false;
            link(body_,TR("Network recovery"),TR("Network technology"),kTechnology);
        } else if (st.modem==ModemState::Booting) {
            w::label(body_,TR("Waiting for modem"),theme::kFontEmphasis);
        } else if (st.modem_voltage_alarm) {
            w::label(body_,TR("Modem voltage alert. Check battery and power."),theme::kFontEmphasis);
            w::label(body_,TR("When power is stable, turn the modem off and on in Cellular services."),theme::kFontSmall);
            lteModeOption();
        } else if (st.sim_lock || st.modem==ModemState::NoSim) {
            link(body_,"SIM",cellular::simState(st),kSim);
        } else if (st.modem==ModemState::Error) {
            w::label(body_,st.last_error.empty()?TR("Modem not responding"):st.last_error,theme::kFontSmall);
        } else return false;
        return true;
    }

    void buildTechnology(lv_obj_t* pg) {
        w::header(pg,TR("Network technology"),LV_SYMBOL_REFRESH,[this]{refreshSim();});
        body_=w::scrollBody(pg);
        const auto& st=shell::model().status;
        if (cellular::serving(st)) diagnostic(TR("Current network"),st.radio_tech);
        else info(body_,TR("Current network"),modemText(st));
        if (networkBlocked(st,true)) return;
        if (st.tool_id==11) toolFeedback(st);
        if (cellular::offerRecovery(st))
            w::label(body_,TR("The modem stopped responding. Choose Automatic or LTE to reconnect at startup."),theme::kFontSmall);
        for (int code:cellular::technologies) {
            if (!shell::canSelectTechnology(code)) continue;
            const auto hint=code==2 ? (shell::canSelectTechnology(13) ? TR("4G LTE / 2G GSM") : "") :
                            code==38 ? TR("Calls require VoLTE.") : "GSM / GPRS / EDGE";
            auto* row=w::row(body_,cellular::technologyLabel(code),hint,cellular::technology(st)==code ? LV_SYMBOL_OK : "",
                   [this,code]{if (toolReady()) shell::selectTechnology(code);});
            if (!*hint) continue;
            auto* detail=lv_obj_get_child(row,-1);
            lv_label_set_long_mode(detail,LV_LABEL_LONG_WRAP);
            lv_obj_set_height(detail,LV_SIZE_CONTENT);
        }
    }

    bool operatorCompatible(const std::string& act) {
        const auto mode=cellular::technology(shell::model().status);
        if (!((mode==38 && (act=="0" || act=="3")) || (mode==13 && act=="7"))) return true;
        w::notice(TR("Network technology"),TR("Change network technology before selecting this network."));
        return false;
    }

    void selectOperator(const std::string& plmn,const std::string& act) {
        if (!toolReady()) return;
        const bool automatic=plmn.empty();
        if (!automatic && !operatorCompatible(act)) return;
        auto title=automatic ? std::string(TR("Automatic")) : plmn+" "+modem::tools::accessLabel(act);
        std::string message;
        if (act=="0" || act=="3") { // GSM or EDGE
            message=cellular::gsmWarning();
            message+='\n';
        }
        message+=automatic ? TR("Let the SIM choose the network? Service may pause.") :
            TR("Use this network only? You may lose service or pay roaming fees.");
        w::confirm(title,message,
            TR("Apply"),[this,plmn,act]{
                if (isOpen() && top().kind==kOperators && (plmn.empty() || operatorCompatible(act)))
                    submitTool(modem::SimAction::SelectOperator,plmn,act);
            },TR("Cancel"));
    }

    void buildOperators(lv_obj_t* pg) {
        w::header(pg,TR("Network selection"),LV_SYMBOL_REFRESH,[this]{refreshSim();});
        body_=w::scrollBody(pg);
        const auto& st=shell::model().status;
        diagnostic(TR("Operator"),st.operator_name,cellular::unavailable(st));
        info(body_,TR("Selection"),selectionLabel(st));
        if (networkBlocked(st,false)) return;
        w::row(body_,TR("Automatic"),"",st.operator_known && !st.operator_manual ? LV_SYMBOL_OK : "",
               [this]{selectOperator({},{});});
        w::row(body_,TR("Scan networks"),"",LV_SYMBOL_REFRESH,[this]{
            if (!toolReady()) return;
            w::confirm(TR("Scan networks"),TR("This search disconnects the network for up to several minutes. Calls, including SOS, may be delayed."),
                TR("Scan"),[this]{
                    if (isOpen() && top().kind==kOperators) submitTool(modem::SimAction::ScanOperators);
                },TR("Cancel"));
        });
        if (st.tool_id==13 || (st.tool_id==12 && !st.tool_ok)) return toolFeedback(st);
        if (st.tool_id!=12) {
            w::label(body_,TR("Automatic lets your SIM choose. Scan to select a network manually. Unavailable networks cannot be selected."),theme::kFontSmall);
            return;
        }
        std::vector<modem::tools::Operator> found;
        if (!modem::tools::parseScan(st.tool_text,found)) {
            w::label(body_,TR("Incomplete network list. Scan again."),theme::kFontSmall);
            return;
        }
        if (st.scan_rejoin_failed)
            w::label(body_,TR("Reconnection failed. Check coverage or choose Automatic."),theme::kFontEmphasis);
        if (found.empty()) w::label(body_,TR("No networks found."),theme::kFontSmall);
        for (const auto& op:found) {
            const auto name=jacce::text::sanitizeUntrusted(op.name,64);
            const auto tech=modem::tools::accessLabel(op.act);
            const bool selectable=op.status!=3 && !op.plmn.empty() && modem::tools::validSelection(op.plmn,op.act);
            const auto status=!selectable ? TR("Unavailable") : op.status==2 ? TR("Current network") :
                op.status==1 ? TR("Available") : TR("Unknown");
            const auto title=(name.empty() ? op.plmn : name)+(*tech ? " · "+std::string(tech) : "");
            const auto detail=name.empty() || name==op.plmn ? std::string(status) : op.plmn+" · "+status;
            auto* row=w::row(body_,title,detail,selectable ? LV_SYMBOL_RIGHT : "",
                selectable ? w::Fn([this,plmn=op.plmn,act=op.act]{selectOperator(plmn,act);}) : w::Fn{});
            auto* description=lv_obj_get_child(row,-1);
            lv_label_set_long_mode(description,LV_LABEL_LONG_WRAP);
            lv_obj_set_height(description,LV_SIZE_CONTENT);
        }
    }

    void sendAt() {
        if (!isOpen() || top().kind!=kAtTerminal || !toolReady()) return;
        auto line=fieldText(0);
        // Physical keys normally enter lower case. Keep parameter text,
        // quoted values and case-sensitive identifiers byte-for-byte.
        for (auto& ch:line) {
            if (ch=='=' || ch=='?') break;
            if (ch>='a' && ch<='z') ch=char(ch-'a'+'A');
        }
        if (line!=fieldText(0)) lv_textarea_set_text(fields_[0],line.c_str());
        if (!modem::tools::validAt(line))
            return w::notice(TR("AT console"),TR("Enter one supported AT command. Use the dedicated menus for network, SIM and calls."));
        auto send=[this,line] {
            if (isOpen() && top().kind==kAtTerminal && line==fieldText(0) && submitTool(modem::SimAction::AtCommand,line))
                push(kAtReply);
        };
        if (modem::tools::readOnlyAt(line)) return send();
        w::confirm(TR("Send command?"),TR("This may change persistent modem settings or interrupt service."),TR("Send"),send,TR("Cancel"));
    }

    void buildAtTerminal(lv_obj_t* pg,unsigned preset) {
        beginPage(pg,TR("AT console"));
        const char* initial=preset && preset<=std::size(modem::tools::commands) ? modem::tools::commands[preset-1] : "AT";
        fields_[0]=field(TR("AT command"),initial,160);
        on_save_=[this]{sendAt();return false;};
        auto* buttons=w::buttonRow(body_);
        w::button(buttons,TR("Send"),[this]{sendAt();});
        w::button(buttons,TR("Clear"),[this]{lv_textarea_set_text(fields_[0],"");});
        w::row(body_,TR("Command list"),"",LV_SYMBOL_RIGHT,[this]{
            std::vector<std::pair<std::string,w::Fn>> groups;
            unsigned n=0;
            for (auto title:{TR("Modem"),TR("Radio"),TR("SIM and registration"),TR("Data and SMS"),TR("Calls and audio")}) {
                groups.emplace_back(title,[this,n]{push(kAtPresets,n);});
                ++n;
            }
            w::choose(TR("Command list"),groups);
        });
        if (shell::model().status.tool_id==14) link(body_,TR("Response"),"",kAtReply);
        w::label(body_,TR("One line, up to 160 ASCII characters. Review before sending. Data may pause."),theme::kFontSmall);
        lv_group_focus_obj(fields_[0]);
    }

    void buildAtPresets(lv_obj_t* pg,unsigned group) {
        beginPage(pg,TR("Command list"));
        static constexpr SettingLabel help[]={
            "Connection test","Identification","Manufacturer","Model","Baseband","Capabilities",
            "Signal","Serving cell","Radio technology","Preferred mode","Operator","Radio power",
            "SIM lock","PIN attempts","SIM provider","GSM / CS registration","GPRS registration","LTE registration",
            "Data attached","Active contexts","Access points","IP addresses","SMS centre","SMS storage",
            "Active calls","Last call error","Caller ID","Mute","Microphone gain","Call volume"
        };
        static_assert(std::size(help)==std::size(modem::tools::commands));
        if (group>=std::size(help)/6) return;
        for (unsigned i=group*6;i<group*6+6;++i) {
            w::row(body_,modem::tools::commands[i],help[i].text(),LV_SYMBOL_RIGHT,[this,i] {
                if (isOpen() && top().kind==kAtPresets && onBack()) replace(kAtTerminal,i+1);
            });
        }
    }

    void buildAtReply(lv_obj_t* pg) {
        beginPage(pg,TR("Response"));
        const auto& st=shell::model().status;
        if (st.tool_id!=14 || !shell::ownerUnlocked()) {
            w::label(body_,TR("Unavailable"));
            return;
        }
        w::label(body_,st.tool_busy ? TR("Waiting for modem") : st.tool_ok ? "OK" : TR("Failed"),theme::kFontEmphasis);
        if (!st.tool_busy && !st.tool_text.empty())
            w::label(body_,jacce::text::sanitizeUntrusted(st.tool_text,st.tool_text.size()),theme::kFontSmall);
    }
