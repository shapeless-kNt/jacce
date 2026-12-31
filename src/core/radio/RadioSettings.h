#pragma once

#include "config/UserConfig.h"
#include "radio/RnodePreamble.h"

enum class RadioApply : uint8_t { Applied, Pending, RebootRequired, Unavailable };

inline long radioPreamble(const UserSettings& settings) {
    const long minimum = RnodePreamble::symbols(settings.loraSF, settings.loraBW, settings.loraCR);
    return settings.loraPreamble > minimum ? settings.loraPreamble : minimum;
}

template<class Radio>
bool radioNetworkMatches(Radio& radio, const UserSettings& settings) {
    return radio.getFrequency() == settings.loraFrequency &&
           radio.getSpreadingFactor() == settings.loraSF &&
           radio.getSignalBandwidth() == settings.loraBW &&
           radio.getCodingRate4() == settings.loraCR;
}

template<class Radio>
bool radioSettingsMatch(Radio& radio, const UserSettings& settings) {
    return radioNetworkMatches(radio, settings) &&
           radio.getTxPower() == settings.loraTxPower &&
           radio.getPreambleLength() == radioPreamble(settings);
}

template<class Radio>
void writeRadioSettings(Radio& radio, const UserSettings& settings, bool enterRx = true) {
    radio.setFrequency(settings.loraFrequency);
    radio.setSpreadingFactor(settings.loraSF);
    radio.setSignalBandwidth(settings.loraBW);
    radio.setCodingRate4(settings.loraCR);
    radio.setTxPower(settings.loraTxPower);
    radio.setPreambleLength(radioPreamble(settings));
    if (enterRx) radio.receive();
}

template<class Radio>
void applyRadioSettings(Radio& radio, const UserSettings& settings) {
    if (!settings.loraEnabled) { radio.sleep(); return; }
    if (!radioSettingsMatch(radio, settings)) writeRadioSettings(radio, settings);
}

template<class Radio, class Owner, class NetworkChanged>
RadioApply applyLiveRadioSettings(Radio& radio, Owner& owner, const UserSettings& settings,
                                 bool accepting, NetworkChanged networkChanged) {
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

    // Keep admission paused until the old paths and link leases are retired.
    if (!radioNetworkMatches(radio, settings)) {
        const bool ready = owner.beginNewNetwork();
        networkChanged();
        if (!ready) return RadioApply::Unavailable;
    }
    writeRadioSettings(radio, settings);
    owner.pauseForReconfigure(false);
    if (!radio.isRadioOnline()) return RadioApply::Unavailable;
    return settings.loraEnabled ? RadioApply::Applied : RadioApply::RebootRequired;
}
