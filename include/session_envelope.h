#pragma once
#include <ArduinoJson.h>
#include <utility>

namespace device {
// Only pending collections and Float use an outer version. Older firmware
// must never submit the collection payment to the World Brief endpoint.
inline bool compatible(JsonVariantConst s,int version) {
  if (version==4) return s["float"].is<JsonObjectConst>() && s["dailyPending"].isUnbound();
  return version==5 && s["dailyPending"]==true && s["phase"]=="pending" &&
    s["mode"]=="brief" && s["briefTen"]==true && s["dailyMix"]==true &&
    s["dailyAttempt"].is<int>() && s["dailyAttempt"].as<int>()>0 && s["float"].isUnbound();
}

template<class Text>
bool protectedSession(const JsonDocument &session,Text &plain) {
  const int version=session["dailyPending"].isUnbound()?4:5;
  if (!compatible(session.as<JsonVariantConst>(),version)) return false;
  JsonDocument envelope;
  envelope["version"]=version;
  if (!envelope["session"].set(session) || envelope.overflowed()) return false;
  return serializeJson(envelope,plain)==measureJson(envelope);
}

inline bool unwrapSession(JsonDocument &doc) {
  int version=doc["version"] | 0;
  if (version!=4 && version!=5) return true;
  if (!compatible(doc["session"].as<JsonVariantConst>(),version)) return false;
  JsonDocument nested;
  if (!nested.set(doc["session"]) || nested.overflowed()) return false;
  doc=std::move(nested);
  return true;
}
}
