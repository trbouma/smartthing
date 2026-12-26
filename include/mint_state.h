#pragma once
#include "recovery.h"
#include "device_store.h"
#include "funding.h"
#include "proof_id.h"

namespace recovery {
inline bool check(const JsonDocument &doc,Plan &plan) {
  unsigned mask=0;
  if (!tender::restore(doc,mask) || !mask ||
      proofId("smartthing-test")!="0241ca3c79a4c9275fe9f32e3eafbe82f3d17f898ff3dcab1979741d5124594506") return false;
  Groups groups;
  for (size_t i=0;i<=reserves::list(doc).size();++i) {
    JsonVariantConst item=i?reserves::list(doc)[i-1]:doc.as<JsonVariantConst>();
    std::set<std::string> secrets;
    if (!device::validToken(item["token"],item["amount"],&secrets)) return false;
    groups.emplace_back();
    for (const auto &secret:secrets) {
      auto id=proofId(secret);
      if (id.size()!=66) return false;
      groups.back().push_back(id);
      delay(1);
    }
  }
  return checkGroups(doc,groups,plan,[](const char *path,JsonDocument &response,
                                       const JsonDocument *request) {
    return funding::call(path,response,request);
  });
}
}
