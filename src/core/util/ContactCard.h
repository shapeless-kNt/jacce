#pragma once

#include <string>

namespace rs {

std::string contactCardPayload(const std::string& name, const std::string& destination,
                               const std::string& identity, const std::string& publicKeyHex);

std::string legacyContactPayload(const std::string& destination, const std::string& publicKeyHex);
}
