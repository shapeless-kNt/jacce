#include "util/InflateAsset.h"

extern "C" bool jacce_inflate_ink_pool(const uint8_t* packed,size_t packedSize,uint8_t* raw,size_t rawSize) {
    return jacce::assets::inflateInto(packed,packedSize,raw,rawSize);
}
