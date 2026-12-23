#include "contract.h"
#include <cassert>
#include <fstream>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==2);
  std::ifstream terms(argv[1]);
  JsonDocument t;
  assert(!deserializeJson(t,terms));
  assert(contract::matches(t.as<JsonVariantConst>()));
  for (auto key: {"route_id","price","mint","keyset","unit","model","preview","paid_stub","challenge","early_reply"}) {
    JsonDocument changed=t;
    changed[key]="different";
    assert(!contract::matches(changed.as<JsonVariantConst>()));
  }
  using contract::Outcome;
  JsonDocument r;
  auto assess=[&](bool early) { return contract::assess(r.as<JsonVariantConst>(),early); };
  assert(assess(false)==Outcome::Invalid);
  r["model"]=contract::model;
  r["choices"][0]["message"]["role"]="assistant";
  r["choices"][0]["message"]["content"]="Example";
  assert(assess(false)==Outcome::Settled);
  assert(assess(true)==Outcome::Invalid);
  r["settlement"]="pending";
  assert(assess(true)==Outcome::Invalid);
  r["ticket"]=std::string(64,'a');
  assert(assess(true)==Outcome::Waiting);
  assert(assess(false)==Outcome::Invalid);
  r["settlement"]="review";
  assert(assess(true)==Outcome::Invalid);
  r["settlement"]="settled";
  assert(assess(true)==Outcome::Settled);
  r["payment"]["change"]=1;
  assert(assess(true)==Outcome::Invalid);
  t["change"]["max_tender"]=100;
  assert(contract::changeOffer(t.as<JsonVariantConst>(),100));
  assert(!contract::changeOffer(t.as<JsonVariantConst>(),101));
  t["change"]["max_tender"]=2000;
  assert(contract::changeOffer(t.as<JsonVariantConst>(),1000));
  assert(!contract::changeOffer(t.as<JsonVariantConst>(),1001));
  t["change"]["max_tender"]=10;
  assert(!contract::changeOffer(t.as<JsonVariantConst>(),100));
  auto p=r["payment"];
  for (auto name: {"mint","unit","keyset"}) p[name]=t[name];
  p["received"]=100;
  p["charged"]=1;
  p["change"]=99;
  p["change_token"]="cashuBsynthetic";
  auto split=[&]() {return contract::assess(r.as<JsonVariantConst>(),true,100,"cashuBoriginal");};
  assert(split()==Outcome::Settled);
  for (auto field: {"mint","unit","keyset","received","charged","change","change_token"}) {
    JsonDocument bad=r;
    bad["payment"][field]="wrong";
    assert(contract::assess(bad.as<JsonVariantConst>(),true,100)==Outcome::Invalid);
  }
  p["received"]=1000; p["change"]=999;
  assert(contract::assess(r.as<JsonVariantConst>(),true,1000)==Outcome::Settled);
  p["change"]=998;
  assert(contract::assess(r.as<JsonVariantConst>(),true,1000)==Outcome::Invalid);
  p["received"]=1001; p["change"]=1000;
  assert(contract::assess(r.as<JsonVariantConst>(),true,1001)==Outcome::Invalid);
  p["received"]=100;
  p["change"]=98;
  assert(split()==Outcome::Invalid);
  p["change"]=99;
  r["settlement"]="pending";
  assert(split()==Outcome::Invalid);
  std::cout<<"Offer and settlement tests passed\n";
}
