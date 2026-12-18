#pragma once

#include "config/BoardConfig.h"
#if defined(RSM9)
#include "radio/LR1110Radio.h"
using BoardRadio = LR1110Radio;
#else
#include "radio/SX1262.h"
using BoardRadio = SX1262;
#endif
