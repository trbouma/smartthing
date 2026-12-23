#include "reserves.h"
#include <cassert>
#include <iostream>

static JsonDocument reboot(const JsonDocument &doc) {
  JsonDocument restored;
  std::string wire;
  serializeJson(doc,wire);
  assert(!deserializeJson(restored,wire));
  return restored;
}

int main() {
  using namespace reserves;
  auto valid=[](const char *t,int n) { return t && *t && n>=1 && n<=100; };
  // Adding a reserve to a paused conversation and rebooting keeps the last turn.
  JsonDocument chat;
  chat["mode"]="chatterbox";
  chat["phase"]="answer";
  chat["chatTopic"]="Moon";
  chat["chatTurn"]=2;
  chat["chatPaused"]=true;
  chat["answer"]="Who called?";
  chat["amount"]=42;
  chat["token"]="current";
  assert(append(chat,"refill",10));
  chat=reboot(chat);
  assert(restore(chat,42,valid) && total(chat)==10 && chat["token"]=="current");
  assert(chat["chatPaused"]==true && chat["chatTurn"]==2 && chat["chatTopic"]=="Moon");
  assert(chat["answer"]=="Who called?" && chat["phase"]=="answer" && chat["mode"]=="chatterbox");
  JsonDocument doc;
  doc["version"]=1;
  doc["phase"]="pending";
  doc["body"]="identical request";
  doc["quote"]="quote";
  doc["key"]="existing key";
  doc["amount"]=1;
  doc["token"]="active";
  assert(restore(doc,1,valid) && !total(doc));
  doc["reserve"]="first";
  doc["reserveAmount"]=5;
  auto disk=reboot(doc);
  assert(restore(doc,1,valid) && total(doc)==5 && list(doc).size()==1);
  assert(doc["key"]=="existing key" && doc["body"]=="identical request" &&
         doc["quote"]=="quote" && doc["phase"]=="pending");
  assert(!append(doc,"first",5));
  assert(append(doc,"second",3));
  assert(append(doc,"third",9));
  assert(total(doc)==17);
  doc=reboot(doc);
  assert(restore(doc,1,valid));
  assert(!restore(doc,0,valid));
  int amount=1;
  std::string next;
  assert(!promote(doc,next,amount,valid));
  amount=0;
  assert(!promote(doc,next,amount,[](const char*,int){return false;}));
  assert(total(doc)==17);
  auto prior=reboot(doc);
  for (std::string expected:{"first","second","third"}) {
    amount=0;
    assert(promote(doc,next,amount,valid) && next==expected);
    doc["token"]=next;
    doc["amount"]=amount;
    doc["phase"]="answer";
    doc=reboot(doc);
    assert(restore(doc,amount,valid));
    if (expected=="first") assert(amount==5 && total(doc)==12);
    if (expected=="second") assert(amount==3 && total(doc)==9);
    if (expected=="third") assert(amount==9 && !total(doc));
  }
  assert(restore(prior,1,valid) && prior["phase"]=="pending" && total(prior)==17);
  assert(restore(disk,1,valid) && total(disk)==5);
  for (unsigned i=0;i<slots;i++) assert(append(doc,std::to_string(i).c_str(),100));
  assert(!append(doc,"excess",1) && total(doc)==800);
  doc["reserves"][2]["amount"]=101;
  assert(!restore(doc,1,valid));
  JsonDocument large;
  assert(append(large,std::string(bytes,'x').c_str(),10));
  assert(!append(large,"extra",1) && used(large)==bytes);
  large["reserveAmount"]=5;
  assert(!restore(large,1,valid));
  std::cout<<"Legacy migration, restore, FIFO promotion and capacity checks passed\n";
}
