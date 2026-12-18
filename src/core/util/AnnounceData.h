#pragma once

#include <Arduino.h>
#include "util/Bytes.h"

rs::Bytes encodeAnnounceName(const String& name, const char* destination = nullptr);
