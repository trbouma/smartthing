#include "tender.h"
#include <cassert>
#include <fstream>
#include <iostream>

static JsonDocument reboot(const JsonDocument &before) {
  std::string bytes;
  serializeJson(before,bytes);
  JsonDocument after;
  assert(!deserializeJson(after,bytes));
  return after;
}

int main(int argc,char** argv) {
  assert(argc==2);
  std::ifstream file(argv[1]);
  JsonDocument terms, session;
  assert(!deserializeJson(terms,file));
  assert(contract::matches(terms.as<JsonVariantConst>()));
  terms["change"]["max_tokens"]=9;
  terms["change"]["max_payment_bytes"]=8192;
  terms["change"]["max_tender"]=100;
  const char *active="cashuBactive";
  session["version"]=2;
  session["phase"]="pending";
  session["token"]=active;
  session["amount"]=45;
  session["body"]="original request";
  session["key"]=std::string(64,'b');
  session["quote"]=terms["change"]["quote"];
  assert(reserves::append(session,"cashuBreserve",32));
  tender::Plan plan;
  auto select=[&](int required=-1,int amount=45) {
    return tender::choose(terms.as<JsonVariantConst>(),session,active,amount,required,plan);
  };
  auto header=[&]() {
    std::string field;
    assert(tender::join(plan,session,active,field));
    return field;
  };
  // An older pending request cannot acquire new inputs, even on a capable server.
  unsigned mask=255;
  assert(tender::restore(session,mask) && mask==0);
  assert(select(mask) && plan.amount==45 && header()==active);
  assert(select() && plan.amount==77 && plan.count==2 && plan.mask==1);
  assert(header()=="cashuBactive,cashuBreserve");
  tender::checkpoint(session,plan.mask);
  auto disk=reboot(session);
  assert(disk["version"]==3);
  JsonDocument answer;
  answer["model"]=contract::model;
  answer["choices"][0]["message"]["role"]="assistant";
  answer["choices"][0]["message"]["content"]="Synthetic answer";
  answer["settlement"]="settled";
  JsonObject p=answer["payment"].to<JsonObject>();
  for (auto key:{"mint","unit","keyset"}) p[key]=terms[key];
  p["received"]=77;
  p["charged"]=1;
  p["change"]=76;
  p["change_token"]="cashuBnew";
  auto assess=[&]() { return contract::assess(answer.as<JsonVariantConst>(),true,plan.amount,active); };
  assert(assess()==contract::Outcome::Settled);
  p["change"]=44;
  assert(assess()==contract::Outcome::Invalid);
  assert(!tender::consume(session,2) && reserves::total(session)==32);
  assert(tender::consume(session,1) && reserves::total(session)==0);
  assert(session["version"]==2 && session["batchMask"].isUnbound());
  // Power failure before the replacement checkpoint leaves all inputs intact.
  session=reboot(disk);
  assert(reserves::restore(session,45,[](const char*,int n){return n==32;}));
  assert(tender::restore(session,mask) && mask==1 && select(mask));
  assert(session["body"]=="original request" && header()=="cashuBactive,cashuBreserve");
  assert(session["quote"]==terms["change"]["quote"] && session["key"]==std::string(64,'b'));
  for (auto key:{"max_tokens","max_payment_bytes","max_tender"}) {
    JsonDocument saved=terms;
    terms["change"].remove(key);
    assert(!select(mask));
    if (std::string(key)!="max_tender") assert(select() && !plan.mask);
    assert(select(-1,1) && !plan.mask && plan.amount==1);
    terms=saved;
  }
  terms["change"]["max_tender"]=76;
  assert(!select(mask) && select() && plan.amount==45);
  terms["change"]["max_tender"]=100;
  terms["change"]["max_payment_bytes"]=25;
  assert(select() && !plan.mask);
  terms["change"]["max_payment_bytes"]=26;
  assert(select() && plan.mask==1);
  terms["change"]["max_payment_bytes"]=8192;
  assert(select(-1,1) && plan.amount==33);
  assert(select(0,1) && plan.amount==1);
  session["batchMask"]=2;
  assert(!tender::restore(session,mask));
  session.remove("batchMask");
  assert(!tender::restore(session,mask));
  // A large reserve stays queued when the smaller one behind it fits.
  session=disk;
  tender::checkpoint(session,0);
  assert(reserves::append(session,"cashuBlarge",50));
  assert(reserves::append(session,"cashuBsmall",23));
  assert(select() && plan.mask==5 && plan.amount==100);
  assert(header()=="cashuBactive,cashuBreserve,cashuBsmall");
  tender::checkpoint(session,plan.mask);
  terms["change"]["max_tokens"]=2;
  assert(!select(5) && select() && plan.mask==1);
  assert(tender::consume(session,5));
  assert(reserves::total(session)==50 && reserves::list(session)[0]["token"]=="cashuBlarge");
  assert(select(-1,100) && !plan.mask);
  terms["change"]["max_tokens"]=9;
  for (int i=0;i<7;i++) assert(reserves::append(session,("cashuB"+std::to_string(i)).c_str(),1));
  assert(select(-1,1) && plan.count==9 && plan.amount==58 && plan.mask==255);
  tender::checkpoint(session,plan.mask);
  assert(tender::restore(session,mask) && mask==255 && tender::consume(session,mask));
  assert(reserves::list(session).size()==0);
  // A previous consolidated payment left 200 active. All eight refills fit.
  session["amount"]=200;
  terms["change"]["max_tender"]=1000;
  for (unsigned i=0;i<8;i++) assert(reserves::append(session,("reserve"+std::to_string(i)).c_str(),100));
  assert(select(-1,200) && plan.count==9 && plan.amount==1000 && plan.mask==255);
  const auto original=header();
  tender::checkpoint(session,plan.mask);
  session=reboot(session);
  assert(tender::restore(session,mask) && mask==255);
  assert(select(mask,200) && header()==original);
  terms["change"]["max_tender"]=100;
  assert(!select(mask,200) && !select(-1,200));
  terms["change"]["max_tender"]=1000;
  assert(select(mask,200) && tender::consume(session,plan.mask));
  assert(reserves::total(session)==0);
  assert(!reserves::append(session,"bad",101));
  assert(reserves::append(session,"one",1));
  assert(select(-1,999) && plan.amount==1000 && plan.count==2);
  assert(select(-1,1000) && plan.count==1);
  assert(!select(-1,1001));
  session["reserves"][0]["amount"]=101;
  assert(!select(-1,200));
  assert(!reserves::restore(session,200,[](const char*,int){return true;}));
  std::cout<<"Combined tender, boundaries, skipped reserves and interrupted retry passed\n";
}
