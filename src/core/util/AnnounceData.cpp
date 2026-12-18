#include "AnnounceData.h"
#include "DisplayName.h"

rs::Bytes encodeAnnounceName(const String& name, const char* destination) {
    char fallback[handheld::DEVICE_NAME_FALLBACK_SIZE];
    const char* label = handheld::deviceDisplayName(name.c_str(), destination, "", fallback);
    const size_t nameLen = handheld::displayNamePrefix(label, strlen(label), 31);
    uint8_t buf[5 + 31];
    size_t i = 0;
    buf[i++] = 0x93;
    buf[i++] = 0xC4;
    buf[i++] = (uint8_t)nameLen;
    if (nameLen) { memcpy(buf + i, label, nameLen); i += nameLen; }
    buf[i++] = 0xC0;
    buf[i++] = 0x90;
    return rs::Bytes(buf, i);
}
