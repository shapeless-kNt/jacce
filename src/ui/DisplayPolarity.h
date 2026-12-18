#pragma once
#include <cstdint>
namespace jacce::ui {

inline bool displayInverted=false;
inline uint8_t physicalInk(bool paper,bool invert){return uint8_t(!paper)^uint8_t(invert);}
}
