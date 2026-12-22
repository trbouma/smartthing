#include "brief.h"
#include "tender.h"
#include <cassert>
#include <fstream>
#include <iostream>

static tm local(int month,int day,int hour,int minute=0) {
  tm t{};
  t.tm_year=126; t.tm_mon=month-1; t.tm_mday=day;
  t.tm_hour=hour; t.tm_min=minute; t.tm_isdst=-1;
  mktime(&t);
  return t;
}

int main(int argc,char** argv) {
  setenv("TZ",brief::eastern,1);
  tzset();
  for (auto date:{local(3,8,0),local(11,1,0),local(12,22,0)}) {
    int count=0, last=0;
    for (int minute=0;minute<1440;minute++) {
      auto now=local(date.tm_mon+1,date.tm_mday,minute/60,minute%60);
      assert(!brief::due(now,last,false));
      int id=brief::due(now,last,true);
      if (id) {
        ++count;
        assert(now.tm_hour==6*count && !now.tm_min);
        last=id;
        assert(!brief::due(now,last,true)); // saved watermark after restart
      }
    }
    assert(count==3);
  }
  assert(local(3,8,6).tm_isdst>0 && !local(11,1,6).tm_isdst);
  assert(!brief::due(local(12,22,11,55),0,true));
  assert(brief::due(local(12,22,12),2026122206,true)==2026122212);
  assert(!brief::due(local(12,22,12,1),0,true));
  assert(!brief::due(local(12,22,6),2026122212,true));
  assert(brief::due(local(1,1,6),2025123118,true));
  assert(std::string(brief::next(local(12,22,18)))=="06:00 tomorrow");
  auto before=local(12,22,11,59), afterNoon=local(12,22,12,1);
  assert(brief::afterManual(mktime(&before),mktime(&afterNoon),0)==2026122212);
  assert(!brief::afterManual(mktime(&before),mktime(&afterNoon),2026122212));
  assert(!brief::afterManual(0,mktime(&afterNoon),0));
  assert(!brief::afterManual(mktime(&before),mktime(&afterNoon)+600,0));
  assert(argc==2 || argc==3);
  if (argc==3) {
    JsonDocument live;
    std::ifstream offer(argv[2]);
    assert(!deserializeJson(live,offer));
    assert(brief::current(live.as<JsonVariantConst>(),time(nullptr)));
    assert(contract::changeOffer(live.as<JsonVariantConst>(),100));
    std::cout<<"Live unpaid World Brief offer accepted\n";
  }
  std::ifstream f(argv[1]);
  JsonDocument t;
  assert(!deserializeJson(t,f));
  assert(contract::matches(t.as<JsonVariantConst>()));
  assert(!brief::matches(t.as<JsonVariantConst>()));
  const std::string id(64,'d');
  time_t now=1800000000;
  const auto cut=brief::utc(now);
  t["route_id"]="world-brief"; t["early_reply"]=false; t["operation"]="briefings";
  t["version"]=1; t["period"]="24h"; t["max_words"]=60; t["max_line_chars"]=64;
  t["reports"]=3; t["cutoff"]=cut; t["expires"]=brief::utc(now+300); t["edition_id"]=id;
  assert(!contract::matches(t.as<JsonVariantConst>()));
  assert(brief::current(t.as<JsonVariantConst>(),now));
  assert(!brief::current(t.as<JsonVariantConst>(),now+301));
  for (auto k:{"price","mint","unit","keyset","model","operation","period","edition_id","reports","early_reply"}) {
    JsonDocument bad=t;
    bad[k]="wrong";
    assert(!brief::current(bad.as<JsonVariantConst>(),now));
  }
  // Preserve the edition, quote and precise batch even if the edition has expired.
  JsonDocument session;
  session["version"]=1;
  session["phase"]="pending";
  session["edition"]=id;
  session["body"]=brief::body(id.c_str());
  session["briefSlot"]=2026122212;
  session["key"]=std::string(64,'a');
  session["quote"]=t["change"]["quote"];
  assert(reserves::append(session,"cashuBreserve",2));
  tender::checkpoint(session,1);
  std::string saved;
  serializeJson(session,saved);
  JsonDocument after;
  assert(!deserializeJson(after,saved));
  unsigned mask=0;
  assert(tender::restore(after,mask) && mask==1);
  assert(after["body"].as<std::string>()==brief::body(after["edition"]));
  assert(after["body"].as<std::string>().size()==brief::bodySize);
  assert(!brief::due(local(12,22,12),after["briefSlot"],true));
  assert(after["key"]==session["key"] && after["quote"]==session["quote"]);
  JsonDocument r;
  assert(!deserializeJson(r,R"({"settlement":"settled","period":"24h",
    "items":[{"region":"Baltic","development":"Talks resume Friday.","analysis":"No date agreed.","source_ids":["s1"]}],
    "sources":[{"id":"s1","publisher":"News Agency"}]})"));
  r["edition_id"]=id; r["cutoff"]=cut; r["model"]=contract::model;
  std::string output;
  auto valid=[&](int amount=1){return brief::receipt(r.as<JsonVariantConst>(),id.c_str(),cut.c_str(),amount,"cashuBoriginal",output);};
  assert(valid() && !valid(3));
  assert(output.find("Impact: No date agreed.")!=std::string::npos);
  assert(brief::ascii("It’s open")=="It's open");
  r["items"][0]["source_ids"][0]="s2"; assert(!valid());
  r["items"][0]["source_ids"][0]="s1";
  r["items"][0]["analysis"]=std::string(57,'x'); assert(!valid());
  r["items"][0]["analysis"]=std::string(56,'x'); assert(valid());
  r["edition_id"]=std::string(64,'e'); assert(!valid()); r["edition_id"]=id;
  r["settlement"]="pending"; assert(!valid()); r["settlement"]="settled";
  auto p=r["payment"].to<JsonObject>();
  for (auto field:{"mint","unit","keyset"}) p[field]=t[field];
  p["received"]=3; p["charged"]=1; p["change"]=2; p["change_token"]="cashuBnew";
  assert(valid(3) && !valid());
  assert(output.find("cashuB")==std::string::npos);
  p["charged"]=2; assert(!valid(3));
  std::cout<<"World Brief schedule, recovery and receipt checks passed\n";
}
