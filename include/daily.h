#pragma once
#include "brief.h"
#include "brief_mix.h"

namespace daily {
constexpr char endpoint[]="/v1/collections?route=daily-mix";
constexpr char terms[]="/api/terms?route=daily-mix";
constexpr char model[]="clear402://daily-mix-v1";

inline const char *purchasePath(brief::Route route) {
  return route==brief::Route::Collection?endpoint:
         route==brief::Route::Gdelt?brief::gdeltEndpoint:brief::endpoint;
}
inline const char *termsPath(brief::Route route) {
  return route==brief::Route::Collection?terms:
         route==brief::Route::Gdelt?brief::gdeltTerms:brief::terms;
}

inline int due(tm local,int last,bool synced) {
  // Keep the collection away from the ten-minute news and display boundaries.
  if (!synced || local.tm_hour!=6 || local.tm_min!=5) return 0;
  int today=(local.tm_year+1900)*10000+(local.tm_mon+1)*100+local.tm_mday;
  return today>last?today:0;
}

inline bool matches(JsonVariantConst t) {
  return contract::asset(t,model) && t["early_reply"]==false &&
    t["operation"]=="daily-mix" && t["route_id"]=="daily-mix" &&
    t["version"]==1 && t["per_category"]==16 && t["challenge"]==contract::challenge;
}

inline bool current(JsonVariantConst t,time_t now) {
  return matches(t) && contract::hexKey(t["edition_id"]) &&
    t["date"]==brief::utc(now).substr(0,10).c_str();
}

// Parse into owned storage so e-paper drawing never references a freed response.
struct Card {
  std::string first,second,by;
  bool parse(const std::string &s,bool poetry) {
    if (s.size()>146 || s.find("://")!=std::string::npos ||
        s.find("cashu")!=std::string::npos) return false;
    for (unsigned char c:s) if (c<32 || c>126) return false;
    auto a=s.find('|');
    if (a==std::string::npos || !a || a>42) return false;
    auto b=s.find('|',a+1);
    if ((b!=std::string::npos)!=poetry) return false;
    first=s.substr(0,a);
    second=s.substr(a+1,b-a-1);
    by=poetry?s.substr(b+1):"";
    return second.size()<=42 && (poetry?(!by.empty() && by.size()<=60 &&
      by.find('|')==std::string::npos):!second.empty());
  }
};

inline bool valid(JsonArrayConst cards) {
  if (cards.size()!=64) return false;
  int i=0;
  for (JsonVariantConst v:cards) {
    Card c;
    if (!v.is<const char*>() || !c.parse(v.as<std::string>(),i/16==2)) return false;
    ++i;
  }
  return true;
}

inline bool receipt(JsonVariantConst r,const char *id,const char *date,int amount,const char *token) {
  return contract::hexKey(id) && r["edition_id"]==id && r["model"]==model &&
    r["date"]==date && r["settlement"]=="settled" &&
    (amount==1?r["payment"].isNull():contract::validChange(r["payment"],amount,token)) &&
    valid(r["cards"].as<JsonArrayConst>());
}

// Alternate downloaded and built-in cards in each category. Sixteen rounds
// per deck give 32 different cards per category before cycling.
inline int index(unsigned cursor,mix::Kind k) {
  if (k==mix::News || k==mix::Block || (cursor/5)%2) return -1;
  unsigned deck=k==mix::History?0:unsigned(k)-1;
  return 16*deck+(cursor/10)%16;
}
}
