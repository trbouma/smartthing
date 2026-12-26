#include "pos_contract.h"
#include <cassert>
#include <iostream>

int main() {
  pos::PublicRequest packet;
  const char *ref="00112233445566778899aabbccddeeff";
  assert(packet.set(ref,2000000000,1999999700));
  for (unsigned i=0;i<16;i++) assert(packet.bytes[i]==17*i);
  assert(packet.bytes[16]==0x77 && packet.bytes[17]==0x35 &&
         packet.bytes[18]==0x94 && packet.bytes[19]==0);
  assert(packet.live(1999999999) && !packet.live(2000000000));
  assert(!packet.set(ref,2000000000,1999999699));
  assert(!packet.set(ref,2000000000,2000000000));
  assert(!packet.set("bad",2000000000,1999999700));
  assert(!packet.live(1999999700));
  JsonDocument d,r,next;
  d["version"]=1;
  d["tokens"].to<JsonArray>();
  auto verify=[](const char *token,std::set<std::string> &held) {
    return !strncmp(token,"cashuB",6) && held.insert(token).second;
  };
  assert(pos::valid(d,verify) && pos::room(d) && !pos::busy(d));
  auto job=d["request"].to<JsonObject>();
  job["key"]=std::string(64,'1');
  job["secret"]=std::string(64,'2');
  assert(pos::creating(job) && pos::valid(d,verify));
  job["quote"]=std::string(32,'3');
  job["expires"]=2000000000;
  assert(pos::waiting(job) && pos::busy(d));
  std::string checkpoint;
  serializeJson(d,checkpoint);
  JsonDocument recovered;
  assert(!deserializeJson(recovered,checkpoint) && pos::valid(recovered,verify));
  r["quote"].set(job["quote"]);
  r["expires"].set(job["expires"]);
  r["amount"]=1;
  r["keyset_id"]=giveaway::keyset;
  r["mint"]=giveaway::mint;
  r["unit"]=giveaway::unit;
  r["token"]="cashuBfirst";
  auto collect=[&](){return pos::collect(recovered,r.as<JsonVariantConst>(),next,verify);};
  for (auto status:{"UNPAID","DETECTED","EXPIRED","PAID"}) {
    r["status"]=status;
    assert(!collect());
  }
  r["status"]="CLAIMED";
  r["amount"]=2;
  assert(!collect());
  r["amount"]=1;
  r["unit"]="sat";
  assert(!collect());
  r["unit"]=giveaway::unit;
  r["quote"]=std::string(32,'4');
  assert(!collect());
  r["quote"].set(job["quote"]);
  assert(collect() && pos::busy(recovered) && !pos::busy(next));
  assert(next["tokens"].size()==1 && next["tokens"][0]=="cashuBfirst");
  assert(!pos::collect(next,r.as<JsonVariantConst>(),d,verify));
  recovered["tokens"].add("cashuBfirst");
  assert(!collect());
  r["token"]="cashuBsecond";
  assert(collect() && next["tokens"].size()==2);
  for (size_t i=2;i<pos::capacity;i++) next["tokens"].add("cashuB"+std::to_string(i));
  assert(!pos::room(next) && pos::valid(next,verify));
  next["request"].set(recovered["request"]);
  assert(!pos::valid(next,verify));
  std::cout<<"POS claim binding, restart, duplicate and capacity checks passed\n";
}
