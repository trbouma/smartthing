#pragma once
#include <ArduinoJson.h>
#include <cstring>

// Pin the asset, provider and price independently of gateway display labels.
namespace contract {
constexpr char model[] = "openrouter://mistralai/mistral-small-3.2-24b-instruct";
constexpr char challenge[] = "creqAo2FhAWF1dGNtdS0wMDgwNTdmMTA0NzkzODNmYW2BeB9odHRwczovL2JyYXppbC1taW50LnNhZmVib3guZGV2";
inline bool matches(JsonVariantConst t) {
  return t["route_id"]=="inference-mistral" && t["model"]==model &&
    t["mint"]=="https://brazil-mint.safebox.dev" && t["unit"]=="cmu-008057f10479383f" &&
    t["keyset"]=="01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7" &&
    t["price"].is<int>() && t["price"]==1 && t["challenge"]==challenge &&
    t["preview"]==false && t["paid_stub"]==false && t["early_reply"].is<bool>();
}

enum class Outcome { Invalid, Waiting, Settled };
inline Outcome assess(JsonVariantConst result, bool early) {
  auto message=result["choices"][0]["message"];
  const char *answer=message["content"];
  if (result["model"]!=model || message["role"]!="assistant" || !answer || !answer[0] ||
      !result["payment"].isNull()) return Outcome::Invalid;
  if (result["settlement"]=="settled" || (!early && result["settlement"].isUnbound()))
    return Outcome::Settled;
  const char *ticket=result["ticket"];
  if (early && result["settlement"]=="pending" && ticket && strlen(ticket)==64 &&
      strspn(ticket,"0123456789abcdef")==64) return Outcome::Waiting;
  return Outcome::Invalid;
}
}
