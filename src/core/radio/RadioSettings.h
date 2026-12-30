#pragma once

#include "config/UserConfig.h"

enum class RadioApply : uint8_t { Applied, Pending, RebootRequired, Unavailable };

template<class Radio>
bool radioSettingsMatch(Radio& radio, const UserSettings& settings) {
    return radio.getFrequency() == settings.loraFrequency &&
           radio.getSpreadingFactor() == settings.loraSF &&
           radio.getSignalBandwidth() == settings.loraBW &&
           radio.getCodingRate4() == settings.loraCR &&
           radio.getTxPower() == settings.loraTxPower &&
           radio.getPreambleLength() == settings.loraPreamble;
}

template<class Radio>
void writeRadioSettings(Radio& radio, const UserSettings& settings, bool enterRx = true) {
    radio.setFrequency(settings.loraFrequency);
    radio.setSpreadingFactor(settings.loraSF);
    radio.setSignalBandwidth(settings.loraBW);
    radio.setCodingRate4(settings.loraCR);
    radio.setTxPower(settings.loraTxPower);
    radio.setPreambleLength(settings.loraPreamble);
    if (enterRx) radio.receive();
}

template<class Radio>
void applyRadioSettings(Radio& radio, const UserSettings& settings) {
    if (!settings.loraEnabled) { radio.sleep(); return; }
    if (!radioSettingsMatch(radio, settings)) writeRadioSettings(radio, settings);
}

template<class Radio, class Owner>
RadioApply applyLiveRadioSettings(Radio& radio, Owner& owner, const UserSettings& settings,
                                 bool accepting = true) {
    if (!accepting) { owner.pauseForReconfigure(false); return RadioApply::Unavailable; }
    if (!radio.isRadioOnline()) { owner.pauseForReconfigure(false); return RadioApply::Unavailable; }
    if (!owner.isOnline()) {
        owner.pauseForReconfigure(false);
        return settings.loraEnabled ? RadioApply::RebootRequired : RadioApply::Unavailable;
    }
    if (radioSettingsMatch(radio, settings)) {
        owner.pauseForReconfigure(false);
        return settings.loraEnabled ? RadioApply::Applied : RadioApply::RebootRequired;
    }
    owner.pauseForReconfigure(true);
    if (!owner.canReconfigure()) return RadioApply::Pending;

    writeRadioSettings(radio, settings);
    owner.pauseForReconfigure(false);
    if (!radio.isRadioOnline()) return RadioApply::Unavailable;
    return settings.loraEnabled ? RadioApply::Applied : RadioApply::RebootRequired;
}
