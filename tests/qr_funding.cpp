#include "qr_contract.h"
#include "session_envelope.h"
#include <cassert>
#include <iostream>

int main() {
  using namespace topup;
  JsonDocument d, r;
  auto reply=r.as<JsonVariantConst>();
  r["unit"]=giveaway::unit;
  r["keyset_id"]=giveaway::keyset;
  r["mint"]=giveaway::mint;
  r["quote"]=quotePath;
  r["status"]="/v1/funding/quote/{quote}";
  r["claim"]=claimPath;
  r["receiver"]=receiver;
  r["relay"]="wss://spurline.safebox.dev";
  r["fee"]=0;
  r["max_amount"]=1000;
  assert(offered(r.as<JsonVariantConst>()));
  r["fee"]=1;
  assert(!offered(r.as<JsonVariantConst>()));

  d["version"]=1;
  d["phase"]="ready";
  d["amount"]=0;
  auto job=d["qrFunding"].to<JsonObject>();
  job["create"]=std::string(64,'a');
  job["secret"]=std::string(64,'b');
  job["retry"]=std::string(64,'c');
  job["quote"]=std::string(32,'0');
  job["expires"]=2000000000;
  assert(pending(job));
  r["quote"]=std::string(32,'0');
  r["amount"]=1;
  r["expires"]=2000000000;
  r["status"]="UNPAID";
  reply=r.as<JsonVariantConst>();
  assert(state(reply,job)==State::Waiting);
  r["status"]="DETECTED";
  assert(state(reply,job)==State::Detected);
  r["status"]="EXPIRED";
  assert(state(reply,job)==State::Expired);
  r["status"]="PAID";
  assert(state(reply,job)==State::Paid);
  r["quote"]=std::string(32,'a');
  assert(state(reply,job)==State::Invalid);
  r["quote"]=std::string(32,'0');
  r["status"]="CLAIMED";
  r["funded_amount"]=1;
  r["token"]="cashuBsynthetic";
  assert(claimed(reply,job));
  r["amount"]=2;
  assert(!claimed(reply,job));
  r["amount"]=1;
  r["unit"]="another-credit";
  assert(!claimed(reply,job));
  r["unit"]=giveaway::unit;
  std::string wire,key(64,'d');
  assert(device::protectedSession(d,wire));
  JsonDocument restored;
  assert(!deserializeJson(restored,wire));
  assert(restored["version"]==7 && device::unwrapSession(restored));
  assert(apply(restored,reply,key.c_str()));
  assert(restored["amount"]==1 && restored["token"]=="cashuBsynthetic");
  assert(!apply(restored,reply,key.c_str()));
  d["phase"]="pending";
  assert(!device::protectedSession(d,wire) && !apply(d,reply,key.c_str()));
  d["phase"]="answer";
  d["amount"]=9;
  d["token"]="cashuBactive";
  d["float"]["left"]=3;
  assert(apply(d,reply,key.c_str()));
  assert(d["amount"]==9 && d["token"]=="cashuBactive" && reserves::total(d)==1);
  assert(d["float"]["left"]==3 && !apply(d,reply,key.c_str()));
  assert(device::protectedSession(d,wire));
  assert(!deserializeJson(restored,wire) && restored["version"]==4);
  assert(device::unwrapSession(restored) && reserves::total(restored)==1);
  std::cout<<"QR funding contract and recovery passed\n";
}
