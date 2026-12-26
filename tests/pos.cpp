#include "pos_contract.h"
#include <cassert>
#include <iostream>

int main() {
  uint8_t frame[pos::chunk+4], payload[990]={};
  payload[480]=0x42;
  assert(pos::frame(payload,990,0,frame)==480 && frame[0]==3 && frame[1]==222);
  assert(pos::frame(payload,990,480,frame)==480 && frame[2]==1 && frame[3]==224 && frame[4]==0x42);
  assert(pos::frame(payload,990,960,frame)==30 && !pos::frame(payload,990,990,frame));
  assert(!pos::frame(payload,65536,0,frame));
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
  // Keep a full till recoverable. A restart cannot authorize a new recipient.
  const std::string wallet(64,'a'),other(64,'b');
  assert(!pos::bind(recovered,wallet.c_str()));
  JsonDocument sweep;
  assert(sweep.set(next));
  assert(!pos::finish(sweep,pos::State::Spent));
  assert(pos::bind(sweep,wallet.c_str()) && pos::busy(sweep) && pos::valid(sweep,verify));
  checkpoint.clear();
  serializeJson(sweep,checkpoint);
  sweep.clear();
  assert(!deserializeJson(sweep,checkpoint) && pos::reserved(sweep) && pos::valid(sweep,verify));
  assert(!pos::bind(sweep,other.c_str()) && pos::bind(sweep,wallet.c_str()));
  assert(!pos::collect(sweep,r.as<JsonVariantConst>(),d,verify));
  std::set<std::string> ids;
  JsonDocument response;
  auto rows=response["states"].to<JsonArray>();
  for (unsigned i=0;i<pos::capacity;i++) {
    std::string id="02"+std::string(62,'0')+std::to_string(10+i);
    ids.insert(id);
    auto row=rows.add<JsonObject>();
    row["Y"]=id;
    row["state"]="UNSPENT";
  }
  auto state=[&]() { return pos::classify(ids,response["states"]); };
  assert(state()==pos::State::Unspent && !pos::finish(sweep,state()));
  rows[0]["state"]="SPENT";
  assert(state()==pos::State::Unknown && !pos::finish(sweep,state()));
  rows[0]["state"]="PENDING";
  assert(state()==pos::State::Unknown);
  for (JsonVariant row:rows) row["state"]="SPENT";
  assert(state()==pos::State::Spent);
  rows[0]["Y"].set(rows[1]["Y"]);
  assert(state()==pos::State::Unknown);
  rows[0]["Y"]=std::string(66,'f');
  assert(state()==pos::State::Unknown);
  rows.remove(0);
  assert(state()==pos::State::Unknown && sweep["tokens"].size()==32);
  auto last=rows.add<JsonObject>();
  last["Y"]=*ids.begin();
  last["state"]="SPENT";
  assert(state()==pos::State::Spent && pos::finish(sweep,state()));
  assert(!pos::busy(sweep) && !sweep["tokens"].size() && pos::valid(sweep,verify));
  assert(!pos::bind(sweep,wallet.c_str()));
  assert(sweep["request"].set(recovered["request"]));
  assert(pos::collect(sweep,r.as<JsonVariantConst>(),d,verify));
  assert(d["tokens"].size()==1 && !pos::busy(d));
  next["request"].set(recovered["request"]);
  assert(!pos::valid(next,verify));
  std::cout<<"POS claim binding, restart, duplicate and capacity checks passed\n";
}
