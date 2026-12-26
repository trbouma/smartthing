#pragma once
#include "contract.h"
#include "float_policy.h"

namespace topup {
constexpr char quotePath[]="/v1/funding/quote";
constexpr char claimPath[]="/v1/funding/claim";
constexpr char receiver[]="npub146jxggcq8l034yjdsydzuwe4c3n5sc7zpk6msrsh4r9ar4n0flzstw7vl7";
constexpr size_t noteLimit=1024;

inline bool identity(JsonVariantConst j) {
  return j["mint"]==giveaway::mint && j["unit"]==giveaway::unit &&
         j["keyset_id"]==giveaway::keyset;
}
inline bool offered(JsonVariantConst j) {
  return identity(j) && j["quote"]==quotePath && j["claim"]==claimPath &&
    j["status"]=="/v1/funding/quote/{quote}" && j["fee"].is<int>() && j["fee"]==0 &&
    j["max_amount"].is<int>() && j["max_amount"]>=1 &&
    j["receiver"]==receiver && j["relay"]=="wss://spurline.safebox.dev";
}
inline bool reference(const char *s) {
  return s && strlen(s)==32 && strspn(s,"0123456789abcdef")==32;
}
inline bool pending(JsonVariantConst j) {
  return contract::hexKey(j["create"]) && contract::hexKey(j["secret"]) &&
    contract::hexKey(j["retry"]) && j["secret"]!=j["create"] &&
    j["secret"]!=j["retry"] && j["retry"]!=j["create"] &&
    reference(j["quote"]) && j["expires"].is<int64_t>() && j["expires"]>0;
}
enum class State { Invalid, Waiting, Detected, Paid, Expired };
inline State state(JsonVariantConst r,JsonVariantConst saved) {
  if (!identity(r) || !r["amount"].is<int>() || r["amount"]!=1 ||
      !reference(r["quote"]) || !r["expires"].is<int64_t>() || r["expires"]<=0 ||
      (!saved.isNull() && (r["quote"]!=saved["quote"] || r["expires"]!=saved["expires"])))
    return State::Invalid;
  if (r["status"]=="UNPAID") return State::Waiting;
  if (r["status"]=="DETECTED") return State::Detected;
  if (r["status"]=="PAID" || r["status"]=="CLAIMED") return State::Paid;
  if (r["status"]=="EXPIRED") return State::Expired;
  return State::Invalid;
}
inline bool claimed(JsonVariantConst r,JsonVariantConst saved) {
  const char *t=r["token"];
  return identity(r) && pending(saved) && r["quote"]==saved["quote"] &&
    r["status"]=="CLAIMED" && r["amount"].is<int>() && r["amount"]==1 &&
    r["funded_amount"].is<int>() && r["funded_amount"]==1 &&
    t && strlen(t)<=noteLimit && !strncmp(t,"cashuB",6);
}

// Accept only Clear Brazil's canonical single-use NUT-18 payment profile.
// The 32-hex quote ID is the only variable field. This also pins the NIP-17
// recipient and relay inside the QR independently of the gateway metadata.
inline bool requestBytes(const uint8_t *raw,size_t n,const char *ref) {
  if (!reference(ref)) return false;
  static const char prefix[]="\xa8" "aa\x01" "aduClear credit transferaix ";
  static const char suffix[]="am\x81x\x1f" "https://brazil-mint.safebox.dev"
    "as\xf5" "at\x81\xa3" "aaxsnprofile1qqs2afryyvqrlhc6jfxczx3w8v6uge6gv0pqmddcpct63j736eh5l3gprfmhxue69uhhxur4wfkxjmn99eekzen9vfhhstnyv4mqcft54d"
    "ag\x81\x82" "anb17atenostrautcmu-008057f10479383fbmp\xf4";
  constexpr size_t offset=sizeof(prefix)-1;
  return n==offset+32+sizeof(suffix)-1 && !memcmp(raw,prefix,offset) &&
    !memcmp(raw+offset,ref,32) && !memcmp(raw+offset+32,suffix,sizeof(suffix)-1);
}

inline bool apply(JsonDocument &session,JsonVariantConst reply,const char *freshKey) {
  if (!claimed(reply,session["qrFunding"]) ||
      (session["phase"]!="ready" && session["phase"]!="answer")) return false;
  const char *t=reply["token"];
  if (session["amount"]==0) {
    if (!contract::hexKey(freshKey) || reserves::list(session).size()) return false;
    session["token"]=std::string(t);
    session["amount"]=1;
    session["key"]=std::string(freshKey);
    session["ticket"]="";
    session["quote"]="";
    if (session["token"].as<std::string>()!=t || session["amount"].as<int>()!=1 ||
        session["key"].as<std::string>()!=freshKey) return false;
  } else if (!reserves::append(session,t,1)) return false;
  session.remove("qrFunding");
  return !session.overflowed();
}
}
