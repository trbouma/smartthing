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
  std::cout<<"Offer and settlement tests passed\n";
}
