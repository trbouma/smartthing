#pragma once
#include "qr_contract.h"
#include <set>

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
inline bool receiving(const JsonDocument &d) { return !d["request"].isUnbound(); }
inline bool reserved(const JsonDocument &d) { return !d["sweep"].isUnbound(); }
inline bool busy(const JsonDocument &d) { return receiving(d) || reserved(d); }

// GATT read payload. The wallet rejects out-of-order or truncated chunks.
constexpr size_t chunk=480;
inline size_t frame(const uint8_t *data,size_t total,size_t offset,uint8_t (&out)[chunk+4]) {
  if (!data || offset>=total || total>95+(topup::noteLimit+1)*capacity) return 0;
  size_t n=total-offset<chunk?total-offset:chunk;
  out[0]=total>>8; out[1]=total; out[2]=offset>>8; out[3]=offset;
  memcpy(out+4,data+offset,n);
  return n;
}

enum class State { Unknown, Unspent, Spent };
// Only a complete, uniform answer about this exact set can advance a sweep.
inline State classify(const std::set<std::string> &ids,JsonVariantConst rows) {
  if (ids.empty() || ids.size()>capacity || !rows.is<JsonArrayConst>() ||
      rows.size()!=ids.size()) return State::Unknown;
  auto left=ids;
  bool spent=rows[0]["state"]=="SPENT";
  for (JsonVariantConst row:rows.as<JsonArrayConst>()) {
    const char *id=row["Y"];
    if (!id || row["Y"].as<JsonString>().size()!=66 || !left.erase(id) ||
        row["state"]!=(spent?"SPENT":"UNSPENT")) return State::Unknown;
  }
  return spent?State::Spent:State::Unspent;
}
inline bool bind(JsonDocument &d,const char *hash) {
  if (receiving(d) || !d["tokens"].size() || !contract::hexKey(hash)) return false;
  if (reserved(d)) return d["sweep"]==hash;
  return d["sweep"].set(std::string(hash));
}
inline bool finish(JsonDocument &d,State state) {
  if (state!=State::Spent || !reserved(d) || receiving(d) || !d["tokens"].size()) return false;
  d["tokens"].as<JsonArray>().clear();
  d.remove("sweep");
  return true;
}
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
  if (reserved(d) && (receiving(d) || !d["tokens"].size() || !contract::hexKey(d["sweep"]))) return false;
  if (receiving(d) && (!room(d) || (!creating(d["request"]) && !waiting(d["request"])))) return false;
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
  if (reserved(current) || !waiting(job) || !room(current) || claim["status"]!="CLAIMED" ||
      topup::state(claim,job)!=topup::State::Paid || !token ||
      strlen(token)>topup::noteLimit || !next.set(current)) return false;
  if (!next["tokens"].add(std::string(token))) return false;
  next.remove("request");
  return valid(next,validate) && next["tokens"].size()==current["tokens"].size()+1;
}
}
