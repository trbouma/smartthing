#pragma once
#include "tender.h"
#include <map>
#include <vector>
#include <string>

namespace recovery {
using Groups=std::vector<std::vector<std::string>>;
struct Plan {
  unsigned spent=0;
  int keep=0, quarantine=0;
};

// Bit zero is the active token. Remaining bits follow the original queue.
// A mixed result across *submitted whole tokens* rules out a successful
// atomic swap of this batch. Never infer failure from a timeout alone.
inline bool classify(const JsonDocument &doc,const Groups &groups,JsonVariantConst rows,Plan &out) {
  unsigned mask=0;
  if (!tender::restore(doc,mask) || !mask || !rows.is<JsonArrayConst>() ||
      groups.size()!=1+reserves::list(doc).size() || groups.size()>9) return false;
  std::map<std::string,bool> states;
  for (JsonVariantConst row:rows.as<JsonArrayConst>()) {
    const char *id=row["Y"];
    if (!id || (row["state"]!="SPENT" && row["state"]!="UNSPENT") ||
        !states.emplace(id,row["state"]=="SPENT").second) return false;
  }
  Plan p;
  for (size_t i=0;i<groups.size();++i) {
    if (groups[i].empty()) return false;
    unsigned spent=0;
    for (const auto &id:groups[i]) {
      auto it=states.find(id);
      if (it==states.end()) return false;
      spent+=it->second;
      states.erase(it);
    }
    int amount=i ? reserves::list(doc)[i-1]["amount"].as<int>() : doc["amount"].as<int>();
    if (amount<1 || amount>(i?credit::maxTopUp:credit::maxTender)) return false;
    if (!spent) p.keep+=amount;
    else {
      if (spent!=groups[i].size()) return false;
      p.spent|=1u<<i;
      p.quarantine+=amount;
    }
  }
  unsigned submitted=1u|(mask<<1);
  if (!states.empty() || !p.spent || (p.spent & ~submitted) || p.spent==submitted) return false;
  out=p;
  return true;
}

// Keep the full set of submitted and skipped proofs. If a large queue needs
// multiple reads, recheck the entire result to avoid classifying a swap
// that settled between pages as a partially spent batch.
constexpr char statePath[]="/v1/funding/checkstate";
template<class Fetch>
bool checkGroups(const JsonDocument &doc,const Groups &groups,Plan &out,Fetch fetch) {
  constexpr size_t limit=128;
  size_t count=0;
  for (const auto &group:groups) count+=group.size();
  JsonDocument snapshot;
  auto rows=snapshot.to<JsonArray>();
  for (unsigned pass=0;pass<(count>limit?2u:1u);++pass) {
    size_t index=0;
    JsonDocument request;
    auto ids=request["Ys"].to<JsonArray>();
    for (const auto &group:groups) for (const auto &id:group) {
      if (!ids.add(id)) return false;
      if (++index<count && ids.size()<limit) continue;
      JsonDocument response;
      if (request.overflowed() || !fetch(statePath,response,&request) ||
          response.overflowed()) return false;
      auto page=response["states"].as<JsonArrayConst>();
      if (page.isNull() || page.size()!=ids.size()) return false;
      for (size_t i=0;i<page.size();++i) {
        auto row=page[i];
        if (row["Y"]!=ids[i] || (row["state"]!="SPENT" && row["state"]!="UNSPENT"))
          return false;
        if (!pass) {
          if (!rows.add(row)) return false;
        } else if (rows[index-page.size()+i]["state"]!=row["state"]) return false;
      }
      ids.clear();
    }
  }
  return !snapshot.overflowed() && classify(doc,groups,snapshot.as<JsonVariantConst>(),out);
}

inline bool prepare(const JsonDocument &doc,const Plan &p,const std::string &key,JsonDocument &next) {
  if (!contract::hexKey(key.c_str()) || doc["key"]==key || !next.set(doc)) return false;
  auto queue=next["reserves"].as<JsonArray>();
  for (size_t i=queue.size();i>0;--i)
    if (p.spent&(1u<<i)) queue.remove(i-1);
  if (p.spent&1) {
    if (!queue.size()) return false;
    next["token"]=queue[0]["token"].as<std::string>();
    next["amount"]=queue[0]["amount"].as<int>();
    queue.remove(0);
  }
  tender::checkpoint(next,0);
  next["key"]=key;
  next.remove("dailyPending");
  next.remove("gdeltPending");
  next["phase"]="ready";
  next["quote"]="";
  next["ticket"]="";
  next["edition"]="";
  next["cutoff"]="";
  return !next.overflowed() && next["key"]==key &&
         next["amount"].as<int>()+reserves::total(next)==p.keep;
}
}
