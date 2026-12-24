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
