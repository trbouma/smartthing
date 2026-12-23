#pragma once
#include <Arduino.h>
#include <string>
#include "controls.h"
#include "blockmonitor.h"

namespace panel {
bool refillLink=false, standaloneHeader=false, backLink=false;
String breakdown;
// Snapshot for the initial draw. Subsequent ticks only update the header.
uint32_t countdownSeconds=0;
bool hasCountdown() {
  return standaloneHeader && refillLink && breakdown.length() && countdownSeconds;
}
}

#if defined(SMARTTHING_WAVESHARE) == defined(SMARTTHING_CROWPANEL)
#error Select exactly one SmartThing display target
#elif defined(SMARTTHING_WAVESHARE)
#include "waveshare.h"
#else
#include "crowpanel.h"
#endif
