#pragma once
#include "contract.h"
#include <ctime>
#include <string>
#include <cstdio>

namespace brief {
constexpr char endpoint[]="/v1/briefings?route=world-brief";
constexpr char terms[]="/api/terms?route=world-brief";
constexpr char gdeltEndpoint[]="/v1/briefings?route=world-brief-gdelt";
constexpr char gdeltTerms[]="/api/terms?route=world-brief-gdelt";
constexpr char gdeltModel[]="openrouter://nvidia/nemotron-3.5-super-vl:free";
constexpr char gdeltCredit[]="https://www.gdeltproject.org/";
enum class Route { Standard, Gdelt, Collection };

// A retry is bound to the durable purchase, never to the current button.
// Unmarked World Brief purchases predate the GDELT edition.
inline Route route(bool retry,JsonVariantConst session,bool manual,bool collection) {
  if (retry) {
    if (session["dailyPending"]==true) return Route::Collection;
    return session["gdeltPending"]==true?Route::Gdelt:Route::Standard;
  }
  return collection?Route::Collection:manual?Route::Gdelt:Route::Standard;
}
constexpr char eastern[]="EST5EDT,M3.2.0/2,M11.1.0/2";
constexpr char prompt[]="World Brief at 06:00, noon and 18:00. One Inference Credit per edition.";

inline bool supported(const char *zone) {
  return zone && (!strcmp(zone,"America/Toronto") || !strcmp(zone,"UTC"));
}

// UTC slots keep the interval stable across daylight saving and restarts.
// Skip missed slots. The first minute is the only purchase window.
constexpr int interval=600;
inline int intervalDue(time_t now,int last,bool synced) {
  if (!synced || now<=0 || now%interval>=60) return 0;
  const int id=now/interval;
  return id>last?id:0;
}
inline int intervalAfterManual(time_t start,time_t end,int last) {
  if (start<=0 || end<=start || end-start>180 || start/interval==end/interval) return 0;
  return intervalDue(end-end%interval,last,true);
}
inline std::string intervalNext(time_t now) {
  time_t boundary=now-now%interval+interval;
  tm local{};
  localtime_r(&boundary,&local);
  char text[8]={};
  strftime(text,sizeof(text),"%H:%M",&local);
  return text;
}

// A local calendar watermark, independent of elapsed uptime and manual purchases.
inline int slot(const tm &local) {
  if (local.tm_min!=0 || (local.tm_hour!=6 && local.tm_hour!=12 && local.tm_hour!=18)) return 0;
  return (local.tm_year+1900)*1000000+(local.tm_mon+1)*10000+local.tm_mday*100+local.tm_hour;
}
inline int due(const tm &local,int last,bool ready) {
  const int id=slot(local);
  return ready && id>last ? id : 0;
}
// A synchronous manual payment can occupy the entire scheduled minute.
// Only bridge a short, observed request, never a reboot or an offline interval.
inline int afterManual(time_t started,time_t ended,int last) {
  if (!started || ended<=started || ended-started>180) return 0;
  tm start{},end{};
  localtime_r(&started,&start);
  localtime_r(&ended,&end);
  if (start.tm_year!=end.tm_year || start.tm_yday!=end.tm_yday ||
      start.tm_hour>=end.tm_hour) return 0;
  end.tm_min=0;
  return due(end,last,true);
}
inline const char *next(const tm &local) {
  return local.tm_hour<6?"06:00":local.tm_hour<12?"12:00":local.tm_hour<18?"18:00":"06:00 tomorrow";
}

inline bool matches(JsonVariantConst t,bool gdelt=false) {
  return contract::asset(t,gdelt?gdeltModel:contract::model) &&
    t["route_id"]==(gdelt?"world-brief-gdelt":"world-brief") &&
    (!gdelt || (t["headlines_only"]==true && t["attribution"]==gdeltCredit)) &&
    t["operation"]=="briefings" && t["version"]==1 && t["period"]==(gdelt?"30m":"24h") &&
    t["max_words"]==60 && t["max_line_chars"]==64 && t["early_reply"]==false;
}

inline std::string utc(time_t now) {
  tm dt{};
  char buffer[24]={};
  gmtime_r(&now,&dt);
  strftime(buffer,sizeof(buffer),"%Y-%m-%dT%H:%M:%SZ",&dt);
  return buffer;
}
inline bool timestamp(const char *s) {
  if (!s || strlen(s)!=20) return false;
  for (int i=0;i<19;i++) {
    if (i==4 || i==7 || i==10 || i==13 || i==16) continue;
    if (s[i]<'0' || s[i]>'9') return false;
  }
  return s[4]=='-' && s[7]=='-' && s[10]=='T' &&
    s[13]==':' && s[16]==':' && s[19]=='Z';
}
inline bool current(JsonVariantConst t,time_t now,bool gdelt=false) {
  const char *cut=t["cutoff"], *expires=t["expires"];
  return matches(t,gdelt) && contract::hexKey(t["edition_id"]) && (t["reports"]|0)>0 &&
    timestamp(cut) && timestamp(expires) && utc(now-300)<=cut && utc(now+60)>=cut &&
    utc(now+5)<expires && utc(now+360)>=expires;
}
constexpr size_t bodySize=sizeof("{\"edition_id\":\"\"}")-1+64;
inline std::string body(const char *id) {
  return contract::hexKey(id)?std::string("{\"edition_id\":\"")+id+"\"}":"";
}

// The panel's built-in font has 64 double-size cells per row. Map each
// UTF-8 code point to one cell so a curly quote cannot displace a number.
inline std::string ascii(const char *s) {
  std::string out;
  if (!s) return out;
  for (auto p=reinterpret_cast<const unsigned char*>(s);*p;++p) {
    if (*p<32 || *p==127 || out.size()>=64) return {};
    if (*p<128) out+=char(*p);
    else {
      unsigned n=*p>=240?3:*p>=224?2:1;
      if (*p<194 || *p>244) return {};
      char c='?';
      if (*p==0xe2 && p[1]==0x80) {
        if (p[2]==0x93 || p[2]==0x94) c='-';
        if (p[2]==0x98 || p[2]==0x99) c=39;
        if (p[2]==0x9c || p[2]==0x9d) c='"';
      }
      for (unsigned i=0;i<n;i++) if ((*++p&0xc0)!=0x80) return {};
      out+=c;
    }
  }
  return out;
}

// Store only verified display lines, never the raw payment envelope.
inline bool receipt(JsonVariantConst r,const char *id,const char *cut,int amount,
                    const char *original,std::string &output,bool gdelt=false) {
  if (!contract::hexKey(id) || !timestamp(cut) || r["edition_id"]!=id ||
      r["cutoff"]!=cut || r["period"]!=(gdelt?"30m":"24h") ||
      r["model"]!=(gdelt?gdeltModel:contract::model) ||
      (gdelt && r["attribution"]!=gdeltCredit) ||
      r["settlement"]!="settled" ||
      (amount==1 ? !r["payment"].isNull() : !contract::validChange(r["payment"],amount,original)))
    return false;
  auto items=r["items"].as<JsonArrayConst>();
  auto sources=r["sources"].as<JsonArrayConst>();
  if (!items.size() || items.size()>3 || !sources.size() || sources.size()>12) return false;
  std::string text=std::string(cut,10)+" "+std::string(cut+11,5)+" UTC";
  if (gdelt) text+=" / GDELT";
  unsigned words=0;
  for (JsonVariantConst item:items) {
    auto ids=item["source_ids"].as<JsonArrayConst>();
    if (!ids.size() || ids.size()>3) return false;
    for (JsonVariantConst ref:ids) {
      bool found=false;
      for (JsonVariantConst src:sources)
        if (ref.is<const char*>() && src["id"]==ref && src["publisher"].is<const char*>() &&
            (!gdelt || timestamp(src["observed_at"]))) found=true;
      if (!found) return false;
    }
    std::string region=ascii(item["region"]), fact=ascii(item["development"]), impact=ascii(item["analysis"]);
    for (const auto *field:{&region,&fact,&impact}) {
      if (field->empty() || field->find("://")!=std::string::npos) return false;
      ++words;
      for (char c:*field) if (c==' ') ++words;
    }
    if (words>60 || region.size()+3+fact.size()>64 || impact.size()+8>64) return false;
    text+="\n"+region+" - "+fact+"\nImpact: "+impact;
  }
  output=text;
  return true;
}
}
