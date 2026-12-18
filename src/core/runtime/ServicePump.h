#pragma once

#include "ServiceMailbox.h"

namespace handheld {

class ServiceHandler {
public:
    virtual ~ServiceHandler() = default;
    virtual void poll() = 0;

    virtual bool readyForCommand() { return true; }

    virtual void execute(uint8_t slot) = 0;
};

class ServicePump {
public:
    ServicePump(ServiceMailbox& mailbox, ServiceHandler& handler)
        : _mailbox(mailbox), _handler(handler) {}
    void tick(uint32_t generation) {
        _handler.poll();
        for (unsigned count = 0; count < 2; ++count) {
            if (!_handler.readyForCommand()) break;
            const auto slot = _mailbox.take();
            if (slot == ServiceMailbox::NoSlot) break;
            if (_mailbox.request(slot).generation != generation) {
                Result stale;
                stale.outcome = Outcome::Stale;
                _mailbox.complete(slot, stale);

            } else {
                _handler.execute(slot);
            }

            _handler.poll();
        }
    }
private:
    ServiceMailbox& _mailbox;
    ServiceHandler& _handler;
};

}
