#include "recovery.h"
#include <cassert>
#include <iostream>
int main() {
  JsonDocument doc,rows,next;
  doc["amount"]=86;
  doc["token"]="active";
  doc["key"]=std::string(64,'a');
  doc["quote"]=std::string(64,'b');
  doc["phase"]="pending";
  doc["hourly"]=true;
  doc["question"]="topic";
  assert(reserves::append(doc,"first",16));
  assert(reserves::append(doc,"second",32));
  tender::checkpoint(doc,3);
  recovery::Groups groups={{"a","b"},{"c"},{"d"}};
  recovery::Plan p;
  auto check=[&](std::string states) {
    rows.clear();
    for (int i=states.size()-1;i>=0;--i) {
      auto row=rows.add<JsonObject>();
      row["Y"]=std::string(1,'a'+i);
      row["state"]=states[i]=='s'?"SPENT":states[i]=='u'?"UNSPENT":"PENDING";
    }
    return recovery::classify(doc,groups,rows.as<JsonVariantConst>(),p);
  };
  for (auto states:{"uuuu","ssss","uupu","suus","uus","uusuextra",""}) assert(!check(states));
  assert(check("uusu"));
  assert(p.keep==118 && p.quarantine==16 && p.spent==2);
  rows[0]["Y"]="a";
  assert(!recovery::classify(doc,groups,rows.as<JsonVariantConst>(),p));
  assert(check("uusu"));
  assert(!recovery::prepare(doc,p,std::string(64,'a'),next));
  assert(recovery::prepare(doc,p,std::string(64,'d'),next));
  assert(doc["phase"]=="pending" && doc["batchMask"]==3 && reserves::total(doc)==48);
  assert(next["phase"]=="ready" && next["key"]!=doc["key"] && next["quote"]=="");
  assert(next["question"]=="topic" && next["hourly"]==true && next["amount"]==86);
  assert(next["version"]==2 && next["batchMask"].isUnbound() && reserves::total(next)==32);
  assert(next["reserves"][0]["token"]=="second");
  assert(check("sssu") && recovery::prepare(doc,p,std::string(64,'e'),next));
  assert(next["amount"]==32 && next["token"]=="second" && reserves::total(next)==0);
  tender::checkpoint(doc,1);
  assert(!check("sssu") && !check("uuus") && check("uusu"));
  doc["phase"]="poll";
  assert(!check("uusu"));
  doc["phase"]="pending";
  tender::checkpoint(doc,0);
  assert(!check("uusu"));
  std::cout<<"Recovery and quarantine checks passed\n";
}
