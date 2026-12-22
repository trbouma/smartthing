#pragma once
#include <Arduino.h>
#include <string>
#include "controls.h"

namespace panel {
bool refillLink=false, standaloneHeader=false, backLink=false;
String breakdown;
}

#if defined(SMARTTHING_WAVESHARE) == defined(SMARTTHING_CROWPANEL)
#error Select exactly one SmartThing display target
#elif defined(SMARTTHING_WAVESHARE)
#include "waveshare.h"
#else
#include "crowpanel.h"
#endif
