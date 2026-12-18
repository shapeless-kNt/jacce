#pragma once

#include <stdint.h>

namespace RustWire {

enum PacketType : uint8_t { PT_DATA = 0, PT_ANNOUNCE = 1, PT_LINKREQUEST = 2, PT_PROOF = 3 };
enum DestType : uint8_t { DT_SINGLE = 0, DT_GROUP = 1, DT_PLAIN = 2, DT_LINK = 3 };

enum Ctx : uint8_t {
    CTX_NONE = 0x00,
    CTX_RESOURCE = 0x01,
    CTX_RESOURCE_ADV = 0x02,
    CTX_RESOURCE_REQ = 0x03,
    CTX_RESOURCE_PRF = 0x05,
    CTX_RESOURCE_ICL = 0x06,
    CTX_RESOURCE_RCL = 0x07,
    CTX_REQUEST = 0x09,
    CTX_RESPONSE = 0x0A,
    CTX_PATH_RESPONSE = 0x0B,
    CTX_KEEPALIVE = 0xFA,
    CTX_LINKIDENTIFY = 0xFB,
    CTX_LINKCLOSE = 0xFC,
    CTX_LINKPROOF = 0xFD,
    CTX_LRRTT = 0xFE,
    CTX_LRPROOF = 0xFF,
};

inline int32_t headerTypeOf(const uint8_t* raw) {
    return ((raw[0] & 0x40) != 0) ? 1 : 0;
}

}
