#pragma once

#if defined(ESP_PLATFORM)

#include "Entropy.h"

namespace jacce::entropy {

class EspEntropySource final : public TrueEntropySource {
public:
    bool open() override;
    void read(uint8_t* out, size_t len) override;
    void close() override;

private:
    bool open_ = false;
};

}

#endif
