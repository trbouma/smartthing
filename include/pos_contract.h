#pragma once
#include "qr_contract.h"

namespace pos {
// The UUID pins the one-credit profile. No token, private key or claim
// credential is accepted by this encoder. Expiry is UTC, network byte order.
struct PublicRequest {
  uint8_t bytes[20]={};
  bool live(int64_t now) const {
    uint32_t expiry=0;
    for (int i=16;i<20;i++) expiry=(expiry<<8)|bytes[i];
    return now>0 && expiry>now && expiry-now<=300;
  }
  bool set(const char *id,int64_t expiry,int64_t now) {
    *this={};
    if (!topup::reference(id) || expiry<=now || expiry>UINT32_MAX || expiry-now>300) return false;
    for (int i=0;i<16;i++) {
      char pair[]={id[2*i],id[2*i+1],0};
      bytes[i]=uint8_t(strtoul(pair,nullptr,16));
    }
    for (int i=19;i>=16;i--) { bytes[i]=uint8_t(expiry); expiry>>=8; }
    return live(now);
  }
};
constexpr size_t capacity=32;
constexpr char quotePath[]="/v1/payment/quote";
constexpr char claimPath[]="/v1/payment/claim";
inline bool busy(const JsonDocument &d) { return !d["request"].isUnbound(); }
inline bool creating(JsonVariantConst j) {
  return contract::hexKey(j["key"]) && contract::hexKey(j["secret"]) &&
         j["key"]!=j["secret"] && j["quote"].isUnbound() && j["expires"].isUnbound();
}
inline bool waiting(JsonVariantConst j) {
  return contract::hexKey(j["key"]) && contract::hexKey(j["secret"]) &&
    j["key"]!=j["secret"] && topup::reference(j["quote"]) &&
    j["expires"].is<int64_t>() && j["expires"]>0;
}
inline bool room(const JsonDocument &d) {
  return d["tokens"].size()<capacity && measureJson(d)<22000;
}
// A direct mint claim has no gateway funded_amount field. Bind the entire
// receipt to the saved quote and reject any previously held proof.
template<class Validate>
bool valid(const JsonDocument &d,Validate validate) {
  if (d.overflowed() || d["version"]!=1 || !d["tokens"].is<JsonArrayConst>() ||
      d["tokens"].size()>capacity) return false;
  if (busy(d) && (!room(d) || (!creating(d["request"]) && !waiting(d["request"])))) return false;
  std::set<std::string> held;
  for (JsonVariantConst item:d["tokens"].as<JsonArrayConst>()) {
    const char *token=item;
    if (!token || strlen(token)>topup::noteLimit || !validate(token,held)) return false;
  }
  return true;
}
template<class Validate>
bool collect(const JsonDocument &current,JsonVariantConst claim,JsonDocument &next,Validate validate) {
  const char *token=claim["token"];
  auto job=current["request"];
  if (!waiting(job) || !room(current) || claim["status"]!="CLAIMED" ||
      topup::state(claim,job)!=topup::State::Paid || !token ||
      strlen(token)>topup::noteLimit || !next.set(current)) return false;
  if (!next["tokens"].add(std::string(token))) return false;
  next.remove("request");
  return valid(next,validate) && next["tokens"].size()==current["tokens"].size()+1;
}
}
