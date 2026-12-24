#pragma once
#include "credit_limits.h"
#include <ArduinoJson.h>
#include <cstring>

// Pin the asset, provider and price independently of gateway display labels.
namespace contract {
constexpr char model[] = "openrouter://mistralai/mistral-small-3.2-24b-instruct";
constexpr char challenge[] = "creqAo2FhAWF1dGNtdS0wMDgwNTdmMTA0NzkzODNmYW2BeB9odHRwczovL2JyYXppbC1taW50LnNhZmVib3guZGV2";
inline bool asset(JsonVariantConst t,const char *expected=model) {
  return t["model"]==expected &&
    t["mint"]=="https://brazil-mint.safebox.dev" && t["unit"]=="cmu-008057f10479383f" &&
    t["keyset"]=="01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7" &&
    t["price"].is<int>() && t["price"]==1 &&
    t["preview"]==false && t["paid_stub"]==false && t["early_reply"].is<bool>();
}

inline bool matches(JsonVariantConst t) {
  return asset(t) && t["route_id"]=="inference-mistral" && t["challenge"]==challenge;
}

inline bool hexKey(const char *s) {
  return s && strlen(s)==64 && strspn(s,"0123456789abcdef")==64;
}
inline bool changeOffer(JsonVariantConst t, int amount) {
  return amount>=2 && amount<=credit::maxTender && t["change"]["max_tender"].is<int>() &&
    t["change"]["max_tender"].as<int>()>=amount && hexKey(t["change"]["quote"]);
}
inline bool validChange(JsonVariantConst p, int amount, const char *original) {
  const char *next=p["change_token"];
  return amount>1 && amount<=credit::maxTender && p["mint"]=="https://brazil-mint.safebox.dev" &&
    p["unit"]=="cmu-008057f10479383f" &&
    p["keyset"]=="01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7" &&
    p["received"].is<int>() && p["received"]==amount &&
    p["charged"].is<int>() && p["charged"]==1 &&
    p["change"].is<int>() && p["change"]==amount-1 && p["fee"].isUnbound() &&
    next && !strncmp(next,"cashuB",6) && strlen(next)<=8192 && strcmp(next,original) &&
    strspn(next,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_=")==strlen(next);
}

enum class Outcome { Invalid, Waiting, Settled };
inline Outcome assess(JsonVariantConst result, bool early, int amount=1, const char *original="") {
  auto message=result["choices"][0]["message"];
  const char *answer=message["content"];
  if (result["model"]!=model || message["role"]!="assistant" || !answer || !answer[0]) return Outcome::Invalid;
  if (amount>1) return result["settlement"]=="settled" &&
      validChange(result["payment"],amount,original) ? Outcome::Settled : Outcome::Invalid;
  if (amount!=1 || !result["payment"].isNull()) return Outcome::Invalid;
  if (result["settlement"]=="settled" || (!early && result["settlement"].isUnbound()))
    return Outcome::Settled;
  const char *ticket=result["ticket"];
  if (early && result["settlement"]=="pending" && ticket && strlen(ticket)==64 &&
      strspn(ticket,"0123456789abcdef")==64) return Outcome::Waiting;
  return Outcome::Invalid;
}
}
