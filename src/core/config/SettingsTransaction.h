#pragma once
#include "config/UserConfig.h"
#include "reticulum/IdentityManager.h"

class SettingsTransaction {
public:

    enum class State : uint8_t { Complete, Pending, Invalid, RecoveryRequired, Busy };
    struct Result {
        State state;
        const char* detail;
        bool complete() const { return state == State::Complete; }
    };

    static Result apply(UserConfig& effective, UserConfig& candidate,
        IdentityManager& identities, SDStore& sd, FlashStore& flash);

    static Result applyScalars(UserConfig& effective, UserScalars scalars,
        IdentityManager& identities, SDStore& sd, FlashStore& flash);

    static Result recover(UserConfig& effective, IdentityManager& identities,
        SDStore& sd, FlashStore& flash);

    template<class Wait> static Result recoverAtBoot(UserConfig& effective, IdentityManager& identities,
            SDStore& sd, FlashStore& flash, Wait wait) {
        for (;;) {
            const auto result = recover(effective, identities, sd, flash);
            if (result.state != State::Busy) return result;
            wait();
        }
    }
    static constexpr size_t PersistedLimit = UserConfig::SnapshotLimit;
private:
    static Result settle(UserConfig& effective, UserConfig& candidate,
        IdentityManager& identities, SDStore& sd, FlashStore& flash);
    static bool bind(UserConfig& config, const std::string& hash);
    static bool matches(const UserConfig& config, const std::string& hash);
};
