#pragma once

#define RSDECK_VERSION_MAJOR 0
#define RSDECK_VERSION_MINOR 5
#define RSDECK_VERSION_PATCH 0
#define RSDECK_VERSION_STRING "0.5b-12"

#ifndef RATSPEAK_BUILD_REVISION
#define RATSPEAK_BUILD_REVISION 0.5b-12
#endif
#ifndef RATSPEAK_BUILD_DIRTY
#define RATSPEAK_BUILD_DIRTY 0
#endif
#define RATSPEAK_STRINGIFY_IMPL(value) #value
#define RATSPEAK_STRINGIFY(value) RATSPEAK_STRINGIFY_IMPL(value)
#define RATSPEAK_COMPONENT_ID(board, role) "RATSPEAK-HANDHELD-COMPONENT:v1:" board ":" role ":" RSDECK_VERSION_STRING ":" RATSPEAK_STRINGIFY(RATSPEAK_BUILD_REVISION) ":" RATSPEAK_STRINGIFY(RATSPEAK_BUILD_DIRTY)

inline void ratspeakRetainComponentId(const char* identity) {
    __asm__ __volatile__("" : : "r"(identity));
}
