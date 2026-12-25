#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace blockmonitor {
// Empty quote means no current price. Never substitute another currency.
inline bool usdQuote(const char *data,size_t length,char (&quote)[24]) {
  quote[0]=0;
  if (!length || length>8192) return false;
  JsonDocument doc;
  if (deserializeJson(doc,data,length,DeserializationOption::NestingLimit(2)) ||
      !doc["USD"].is<unsigned>()) return false;
  unsigned dollars=doc["USD"];
  if (!dollars) return false;
  if (dollars>=1000000)
    snprintf(quote,sizeof quote,"$%u,%03u,%03u USD",dollars/1000000,dollars/1000%1000,dollars%1000);
  else if (dollars>=1000)
    snprintf(quote,sizeof quote,"$%u,%03u USD",dollars/1000,dollars%1000);
  else snprintf(quote,sizeof quote,"$%u USD",dollars);
  return true;
}

constexpr uint32_t interval=600000;
struct Schedule {
  bool started=false;
  uint32_t last=0;
  bool due(uint32_t now) const { return !started || uint32_t(now-last)>=interval; }
  void mark(uint32_t now) { started=true; last=now; }
};

struct Block {
  uint32_t height=0, timestamp=0, transactions=0, bytes=0, weight=0;
  char suffix[13]={};
};

// /api/blocks is newest first. Validate before replacing the last good snapshot.
// A chain reorganization may legitimately replace a block at the same height.
inline bool parse(const char *data, size_t length, Block &out) {
  if (!length || length>8192) return false;
  JsonDocument filter, doc;
  for (const char *key:{"height","timestamp","tx_count","size","weight","id"})
    filter[0][key]=true;
  if (deserializeJson(doc,data,length,DeserializationOption::Filter(filter),
                      DeserializationOption::NestingLimit(4)) || doc.overflowed() ||
      !doc.is<JsonArray>() || !doc.size()) return false;
  JsonVariantConst row=doc[0];
  for (const char *key:{"height","timestamp","tx_count","size","weight"})
    if (!row[key].is<uint32_t>() || !row[key].as<uint32_t>()) return false;
  const char *id=row["id"];
  if (!id || strlen(id)!=64 || strspn(id,"0123456789abcdef")!=64 ||
      row["weight"]>4000000 || row["size"]>row["weight"].as<uint32_t>() ||
      row["tx_count"]>100000) return false;
  out.height=row["height"];
  out.timestamp=row["timestamp"];
  out.transactions=row["tx_count"];
  out.bytes=row["size"];
  out.weight=row["weight"];
  memcpy(out.suffix,id+52,12);
  out.suffix[12]=0;
  return true;
}
}
