#pragma once
#include "reserves.h"
#include "contract.h"

namespace giveaway {
constexpr char mint[]="https://brazil-mint.safebox.dev";
constexpr char unit[]="cmu-008057f10479383f";
constexpr char keyset[]="01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7";
constexpr int maxNote=512-65-12-16;
inline bool configured(JsonVariantConst f) {
  return f["left"].is<int>() && f["left"]>=0 && f["left"]<=1000 &&
         f["floor"].is<int>() && f["floor"]>=1 && f["floor"]<=1000;
}
inline bool pending(const JsonDocument &d) { return !d["float"]["retry"].isUnbound(); }
inline bool held(const JsonDocument &d) { return !d["float"]["packet"].isUnbound(); }
inline bool available(const JsonDocument &d) { return !d["float"]["note"].isUnbound(); }
inline bool eligible(const JsonDocument &d) {
  auto f=d["float"];
  return d["mode"]=="chatterbox" && d["phase"]=="answer" && d["chatPaused"]==false &&
    configured(f) && f["left"]>0 && !held(d) && !pending(d) &&
    d["amount"].as<int>() >= f["floor"].as<int>() + (available(d)?0:1);
}
inline bool offered(const JsonDocument &d) {
  return eligible(d) && available(d) && d["key"].is<const char*>() && d["float"]["turn"]==d["key"];
}
constexpr char splitPath[]="/v1/funding/split";
inline bool supported(JsonVariantConst info,int amount) {
  auto ext=info["funding"];
  return amount>=2 && amount<=credit::maxTender && ext["mint"]==mint &&
    ext["unit"]==unit && ext["keyset_id"]==keyset && ext["split"]==splitPath &&
    ext["fee"].is<int>() && ext["fee"]==0 &&
    ext["max_amount"].is<int>() && ext["max_amount"]>=amount &&
    ext["recovery_seconds"].is<int>() && ext["recovery_seconds"]==86400;
}
// Clear402 forwards the original key to the same Clear receipt, even for
// checkpoints made by firmware that submitted the split directly.
template<class Send>
bool replaySplit(const JsonDocument &d,JsonDocument &result,Send send) {
  const char *token=d["token"],*retry=d["float"]["retry"];
  if (!token || !*token || !contract::hexKey(retry) || d["amount"]<2 ||
      d["amount"]>credit::maxTender || available(d) || held(d)) return false;
  JsonDocument body;
  body["token"]=token;
  body["amount"]=1;
  return !body.overflowed() && send(splitPath,result,&body,retry);
}
template<class Validate>
bool finish(JsonDocument &d,const JsonDocument &r,Validate valid) {
  const int n=d["amount"] | 0;
  const char *note=r["payment"]["token"],*change=r["change"]["token"];
  if (!pending(d) || available(d) || held(d) || n<2 || r["mint"]!=mint ||
      r["unit"]!=unit || r["keyset_id"]!=keyset || r["amount"]!=n ||
      r["payment"]["amount"]!=1 || r["change"]["amount"]!=n-1 ||
      !note || strlen(note)>maxNote || !change || !valid(note,1) || !valid(change,n-1)) return false;
  d["float"]["note"]=std::string(note);
  d["amount"]=n-1;
  d["token"]=std::string(change);
  d["float"].remove("retry");
  return !d.overflowed() && d["float"]["note"]==note && d["token"]==change;
}
inline bool reserve(JsonDocument &d,const std::string &recipient,const std::string &packet) {
  if (!offered(d) || recipient.size()!=162 || packet.size()<=186 || packet.size()>1024) return false;
  auto f=d["float"].as<JsonObject>();
  f["left"]=f["left"].as<int>()-1;
  f["recipient"]=recipient;
  f["packet"]=packet;
  f.remove("turn");
  return !d.overflowed() && f["recipient"]==recipient && f["packet"]==packet;
}
inline void delivered(JsonDocument &d) {
  auto f=d["float"].as<JsonObject>();
  f.remove("packet");
  f.remove("recipient");
  f.remove("note");
}
}
