#pragma once
#include "credit_limits.h"
#include <ArduinoJson.h>
#include <cstring>
#include <string>
#include <set>

// All balances are part of one authenticated session blob. Keep the same
// maximum aggregate bearer size as the old single reserve.
namespace reserves {
constexpr size_t slots=8, bytes=8192;
inline JsonArrayConst list(const JsonDocument &doc) {
  return doc["reserves"].as<JsonArrayConst>();
}
inline int total(const JsonDocument &doc) {
  int sum=0;
  for (JsonVariantConst item:list(doc)) sum+=item["amount"].as<int>();
  return sum;
}
inline size_t used(const JsonDocument &doc) {
  size_t n=0;
  for (JsonVariantConst item:list(doc)) n+=strlen(item["token"] | "");
  return n;
}
inline bool fits(const JsonDocument &doc,size_t size) {
  return list(doc).size()<slots && size<=bytes && used(doc)<=bytes-size;
}

inline bool append(JsonDocument &doc,const char *token,int amount) {
  if (!token || !*token || !credit::topUp(amount) || !fits(doc,strlen(token))) return false;
  for (JsonVariantConst item:list(doc)) if (item["token"]==token) return false;
  if (doc["reserves"].isUnbound()) doc["reserves"].to<JsonArray>();
  JsonObject item=doc["reserves"].as<JsonArray>().add<JsonObject>();
  item["token"]=std::string(token); // copy before the BLE window closes
  item["amount"]=amount;
  doc["version"]=2; // older firmware must fail closed with a queue on disk
  return !doc.overflowed() && item["token"]==token && item["amount"]==amount;
}

// Upgrade in RAM only. An interruption before the next normal save leaves
// the original v1 record readable, including an in-flight body and key.
template<class Validate>
bool restore(JsonDocument &doc,int active,Validate valid) {
  bool legacy=!doc["reserveAmount"].isUnbound() || !doc["reserve"].isUnbound();
  bool queued=!doc["reserves"].isUnbound();
  if (legacy) {
    if (queued || doc["version"].as<int>()!=1 || !doc["reserveAmount"].is<int>() ||
        !append(doc,doc["reserve"].as<const char*>(),doc["reserveAmount"].as<int>())) return false;
    doc.remove("reserve");
    doc.remove("reserveAmount");
  } else if (queued && ((doc["version"].as<int>()!=2 && doc["version"].as<int>()!=3) ||
                        !doc["reserves"].is<JsonArray>())) return false;
  if (list(doc).size()>slots || used(doc)>bytes || (!active && list(doc).size())) return false;
  for (JsonVariantConst item:list(doc)) {
    auto t=item["token"].as<const char*>();
    if (!t || !item["amount"].is<int>() || !credit::topUp(item["amount"].as<int>()) ||
        !valid(t,item["amount"].as<int>())) return false;
  }
  return !doc.overflowed();
}

// Call only after a confirmed final spend. The shared session checkpoint
// persists this removal together with the replacement active token.
template<class Text, class Validate>
bool promote(JsonDocument &doc,Text &next,int &amount,Validate valid) {
  auto queue=doc["reserves"].as<JsonArray>();
  if (amount!=0 || !queue.size()) return false;
  JsonVariantConst first=queue[0];
  const char *t=first["token"].as<const char*>();
  int n=first["amount"] | 0;
  if (!t || !credit::topUp(n) || !valid(t,n)) return false;
  next=t;
  if (next!=t) return false;
  amount=n;
  queue.remove(0);
  return true;
}
}
