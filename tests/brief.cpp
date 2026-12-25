#include "daily.h"
#include "session_envelope.h"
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
  for (uint32_t seed : {0u,0xffffffffu,0x382799u}) {
    bool seen[5][mix::count]={};
    unsigned step=0,paid=0,blocks=0;
    for (unsigned i=0;i<mix::cycle;++i,step=mix::advance(step)) {
      auto k=mix::kind(step);
      assert(unsigned(k)==i%6);
      if (k==mix::Block) {
        assert(daily::index(i,k)==-1);
        ++blocks;
        continue;
      }
      if (k==mix::News) { ++paid; continue; }
      auto idx=mix::index(step,seed);
      assert(!seen[k][idx] && *mix::card(step,seed).first);
      seen[k][idx]=true;
      if (k==mix::Poetry) assert(*mix::card(step,seed).by);
    }
    assert(step==0 && paid==16 && blocks==16);
  }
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
  // Relative to UTC so both repeated local hours have distinct slots.
  for (auto day:{local(3,8,0),local(11,1,0),local(12,22,0)}) {
    time_t base=mktime(&day);
    int seen=0, last=0;
    for (int minute=0;minute<1440;++minute) {
      time_t at=base+minute*60;
      assert(!brief::intervalDue(at,last,false));
      int slot=brief::intervalDue(at,last,true);
      assert(bool(slot)==(minute%10==0));
      if (slot) {
        ++seen;
        last=slot;
        assert(!brief::intervalDue(at+59,last,true));
        assert(!brief::intervalDue(at-600,last,true));
      }
    }
    assert(seen==144);
    assert(brief::intervalAfterManual(base+590,base+670,0)==base/600+1);
    assert(!brief::intervalAfterManual(base+590,base+670,base/600+1));
    assert(!brief::intervalAfterManual(base+590,base+800,0));
    assert(brief::intervalNext(base+599)=="00:10");
  }
  assert(argc==2 || argc==3 || argc==5);
  if (argc==5) {
    JsonDocument live,terms;
    std::ifstream offer(argv[3]),recovery(argv[4]);
    assert(!deserializeJson(live,offer) && !deserializeJson(terms,recovery));
    assert(brief::current(live.as<JsonVariantConst>(),time(nullptr),true));
    assert(!brief::matches(live.as<JsonVariantConst>()));
    assert(brief::matches(terms.as<JsonVariantConst>(),true));
    assert(terms["challenge"]==contract::challenge && terms["change"]==live["change"]);
    assert(contract::changeOffer(live.as<JsonVariantConst>(),98));
    std::cout<<"Live GDELT offer and recovery terms accepted\n";
  }
  if (argc>=3) {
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
  JsonDocument wire=t;
  wire["route_id"]="world-brief-gdelt"; wire["period"]="30m";
  wire["model"]=brief::gdeltModel; wire["headlines_only"]=true;
  wire["attribution"]=brief::gdeltCredit;
  assert(brief::current(wire.as<JsonVariantConst>(),now,true));
  assert(!brief::current(wire.as<JsonVariantConst>(),now));
  assert(!brief::current(t.as<JsonVariantConst>(),now,true));
  assert(!brief::current(wire.as<JsonVariantConst>(),now+301,true));
  for (auto field:{"route_id","period","model","mint","keyset","price","unit","headlines_only","attribution"}) {
    JsonDocument bad=wire;
    bad[field]="wrong";
    assert(!brief::current(bad.as<JsonVariantConst>(),now,true));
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
  using R=brief::Route;
  assert(brief::route(false,{},true,false)==R::Gdelt);
  assert(brief::route(false,{},false,false)==R::Standard);
  assert(brief::route(false,{},false,true)==R::Collection);
  assert(brief::route(true,after.as<JsonVariantConst>(),true,false)==R::Standard);
  assert(!strcmp(daily::purchasePath(R::Standard),brief::endpoint));
  assert(!strcmp(daily::termsPath(R::Collection),daily::terms));
  for (bool batch:{false,true}) {
    JsonDocument purchase=session;
    if (!batch) tender::checkpoint(purchase,0);
    purchase["mode"]="brief";
    purchase["gdeltPending"]=true;
    std::string blob;
    assert(device::protectedSession(purchase,blob));
    JsonDocument boot;
    assert(!deserializeJson(boot,blob) && boot["version"]==6);
    for (auto field:{"dailyPending","gdeltPending","phase","mode"}) {
      JsonDocument bad=boot;
      bad["session"][field]="invalid";
      assert(!device::unwrapSession(bad));
    }
    assert(device::unwrapSession(boot));
    assert(boot.as<JsonVariantConst>()==purchase.as<JsonVariantConst>());
    auto route=brief::route(true,boot.as<JsonVariantConst>(),false,false);
    assert(route==R::Gdelt);
    assert(!strcmp(daily::termsPath(route),"/api/terms?route=world-brief-gdelt"));
    assert(!strcmp(daily::purchasePath(route),"/v1/briefings?route=world-brief-gdelt"));
    assert(tender::restore(boot,mask) && mask==unsigned(batch));
  }
  // A power loss after a collection POST must preserve its route and
  // exact tender, even when the next boot occurs on another day.
  for (bool batch:{false,true}) {
    JsonDocument purchase=session;
    if (!batch) tender::checkpoint(purchase,0);
    purchase["mode"]="brief";
    purchase["briefTen"]=true;
    purchase["dailyMix"]=true;
    purchase["dailyAttempt"]=20261222;
    purchase["dailyPending"]=true;
    std::string blob;
    assert(device::protectedSession(purchase,blob));
    JsonDocument boot;
    assert(!deserializeJson(boot,blob) && boot["version"]==5);
    JsonDocument corrupt=boot;
    corrupt["session"].remove("dailyPending");
    assert(!device::unwrapSession(corrupt));
    assert(device::unwrapSession(boot) && boot["dailyPending"]==true);
    assert(boot.as<JsonVariantConst>()==purchase.as<JsonVariantConst>());
    assert(tender::restore(boot,mask) && mask==unsigned(batch));
    assert(brief::route(true,boot.as<JsonVariantConst>(),false,false)==R::Collection);
    assert(!daily::due(local(12,22,6,5),boot["dailyAttempt"],true));
  }
  JsonDocument floatSession;
  floatSession["version"]=2;
  floatSession["float"]["left"]=3;
  std::string wrapped;
  assert(device::protectedSession(floatSession,wrapped));
  JsonDocument old;
  assert(!deserializeJson(old,wrapped) && old["version"]==4);
  assert(device::unwrapSession(old) && old["float"]["left"]==3);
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
  auto gdeltReceipt=[&](const JsonDocument &doc,int amount=3){
    return brief::receipt(doc.as<JsonVariantConst>(),id.c_str(),cut.c_str(),amount,"cashuBoriginal",output,true);
  };
  assert(!gdeltReceipt(r));
  JsonDocument news=r;
  news["model"]=brief::gdeltModel; news["period"]="30m"; news["attribution"]=brief::gdeltCredit;
  assert(!gdeltReceipt(news));
  news["sources"][0]["observed_at"]=cut;
  assert(gdeltReceipt(news) && output.find("UTC / GDELT")!=std::string::npos);
  assert(!brief::receipt(news.as<JsonVariantConst>(),id.c_str(),cut.c_str(),3,"cashuBoriginal",output));
  news["payment"]["charged"]=2; assert(!gdeltReceipt(news));
  news.remove("payment"); assert(gdeltReceipt(news,1));
  for (auto field:{"edition_id","cutoff","model","period","settlement","attribution"}) {
    JsonDocument bad=news; bad.remove(field); assert(!gdeltReceipt(bad,1));
  }
  p["charged"]=2; assert(!valid(3));
  for (tm morning:{local(3,8,6,5),local(11,1,6,5),local(12,31,6,5)}) {
    int date=daily::due(morning,0,true);
    assert(date && !daily::due(morning,date,true));
    assert(!daily::due(morning,date+1,true) && !daily::due(morning,0,false));
    morning.tm_min++;
    assert(!daily::due(morning,0,true));
  }
  assert(!daily::due(local(12,22,18,5),0,true));
  for (unsigned offset=0;offset<5;offset++) {
    bool found[64]={};
    unsigned cursor=0,step=offset;
    for(unsigned n=0;n<2*mix::cycle;n++,step=mix::advance(step)) {
      if (mix::kind(step)==mix::Block) continue;
      int i=daily::index(cursor++,mix::kind(step));
      if (i<0) continue;
      assert(i<64 && !found[i]);
      found[i]=true;
    }
    for (bool seen:found) assert(seen);
  }
  assert(!daily::matches(t.as<JsonVariantConst>()));
  auto date=cut.substr(0,10);
  t["model"]=daily::model; t["route_id"]="daily-mix"; t["operation"]="daily-mix";
  t["per_category"]=16; t["date"]=date; t["challenge"]=contract::challenge;
  assert(daily::current(t.as<JsonVariantConst>(),now));
  assert(!daily::current(t.as<JsonVariantConst>(),now+86400));
  assert(!brief::matches(t.as<JsonVariantConst>()));
  for (auto k:{"price","mint","unit","keyset","model","operation","date","edition_id","challenge","per_category"}) {
    JsonDocument bad=t;
    bad[k]="wrong";
    assert(!daily::current(bad.as<JsonVariantConst>(),now));
  }
  p["charged"]=1;
  r["date"]=date; r["model"]=daily::model;
  JsonArray cards=r["cards"].to<JsonArray>();
  for (int i=0;i<64;++i) cards.add(std::to_string(i)+(i/16==2?"||Poet":"|line"));
  auto received=[&](int amount=3){return daily::receipt(r.as<JsonVariantConst>(),id.c_str(),
    date.c_str(),amount,"cashuBoriginal");};
  assert(received() && !received(1));
  JsonDocument cache;
  std::string stored;
  serializeJson(cards,stored);
  assert(stored.find("cashuB")==std::string::npos && !deserializeJson(cache,stored));
  assert(cache.as<JsonArrayConst>()==JsonArrayConst(cards));
  p["change"]=1; assert(!received());
  r.remove("payment"); assert(received(1));
  r["settlement"]="pending"; assert(!received(1)); r["settlement"]="settled";
  cards[32]="No attribution|line"; assert(!received(1));
  cards[32]="Verse||Author"; assert(received(1));
  cards[3]="https://example.com|x"; assert(!received(1));
  cards[3]="Fact|line"; cards.remove(63); assert(!received(1));
  std::cout<<"World Brief schedule, recovery and receipt checks passed\n";
}
