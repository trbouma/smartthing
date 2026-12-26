#pragma once
#include <ArduinoJson.h>
#include <utility>

namespace device {
// Wrap nonstandard pending payments so older firmware fails closed
// instead of retrying a collection or GDELT payment on the standard route.
inline bool compatible(JsonVariantConst s,int version) {
  if (version==7)
    return s["qrFunding"].is<JsonObjectConst>() &&
      (s["phase"]=="ready" || s["phase"]=="answer") &&
      s["gdeltPending"].isUnbound() && s["dailyPending"].isUnbound() &&
      s["float"]["retry"].isUnbound() && s["float"]["packet"].isUnbound();
  if (!s["qrFunding"].isUnbound()) return false;
  if (version==6)
    return s["gdeltPending"]==true && s["mode"]=="brief" && s["phase"]=="pending" &&
      s["dailyPending"].isUnbound() && s["float"].isUnbound();
  if (!s["gdeltPending"].isUnbound()) return false;
  if (version==4) return s["float"].is<JsonObjectConst>() && s["dailyPending"].isUnbound();
  return version==5 && s["dailyPending"]==true && s["phase"]=="pending" &&
    s["mode"]=="brief" && s["briefTen"]==true && s["dailyMix"]==true &&
    s["dailyAttempt"].is<int>() && s["dailyAttempt"].as<int>()>0 && s["float"].isUnbound();
}

template<class Text>
bool protectedSession(const JsonDocument &session,Text &plain) {
  const int version=!session["qrFunding"].isUnbound()?7:
                    !session["gdeltPending"].isUnbound()?6:
                    session["dailyPending"].isUnbound()?4:5;
  if (!compatible(session.as<JsonVariantConst>(),version)) return false;
  JsonDocument envelope;
  envelope["version"]=version;
  if (!envelope["session"].set(session) || envelope.overflowed()) return false;
  return serializeJson(envelope,plain)==measureJson(envelope);
}

inline bool unwrapSession(JsonDocument &doc) {
  int version=doc["version"] | 0;
  if (version!=4 && version!=5 && version!=6 && version!=7) return true;
  if (!compatible(doc["session"].as<JsonVariantConst>(),version)) return false;
  JsonDocument nested;
  if (!nested.set(doc["session"]) || nested.overflowed()) return false;
  doc=std::move(nested);
  return true;
}
}
