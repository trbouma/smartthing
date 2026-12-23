#pragma once
#include "contract.h"
#include "reserves.h"

namespace tender {
// Indices refer to the ordered reserves in the same encrypted checkpoint.
// The active token is always first. Zero selected reserves is the old path.
struct Plan {
  unsigned mask=0;
  int amount=0;
  size_t length=0;
  unsigned count=1;
};

inline bool choose(JsonVariantConst terms, const JsonDocument &doc, const char *token,
                   int amount, int required, Plan &out) {
  if (!token || amount<0 || amount>credit::maxTender || required < -1 || required>255) return false;
  Plan plan;
  plan.amount=amount;
  plan.length=strlen(token);
  if (plan.length>8192 || bool(amount)!=bool(plan.length)) return false;
  auto change=terms["change"];
  const int maxTokens=change["max_tokens"] | 0;
  const int maxBytes=change["max_payment_bytes"] | 0;
  if (amount && required!=0 && maxTokens>=2 && maxBytes>0) {
    unsigned bit=1;
    for (JsonVariantConst item:reserves::list(doc)) {
      if (bit>128) return false;
      int n=item["amount"] | 0;
      const char *value=item["token"];
      if (!credit::topUp(n) || !value || !*value) return false;
      size_t size=plan.length+1+strlen(value);
      if ((required<0 || (unsigned(required)&bit)) && plan.count<unsigned(maxTokens) &&
          size<=8192 && size<=size_t(maxBytes) && contract::changeOffer(terms,plan.amount+n)) {
        plan.mask|=bit;
        plan.length=size;
        plan.amount+=n;
        ++plan.count;
      }
      bit<<=1;
    }
  }
  // Never shrink a retry or add a reserve to a single-token recovery.
  if (required>=0 && plan.mask!=unsigned(required)) return false;
  if (plan.amount>1 && !contract::changeOffer(terms,plan.amount)) return false;
  out=plan;
  return true;
}

template<class Text>
bool join(const Plan &plan,const JsonDocument &doc,const char *active,Text &field) {
  field=active;
  unsigned bit=1;
  for (JsonVariantConst item:reserves::list(doc)) {
    if (plan.mask&bit) {
      field+=',';
      field+=item["token"].as<const char*>();
    }
    bit<<=1;
  }
  return field.length()==plan.length;
}

inline bool restore(const JsonDocument &doc,unsigned &mask) {
  mask=0;
  if (doc["version"]!=3) return doc["batchMask"].isUnbound();
  if (doc["phase"]!="pending" || !doc["batchMask"].is<unsigned>() ||
      !contract::hexKey(doc["quote"])) return false;
  mask=doc["batchMask"].as<unsigned>();
  return mask && mask<(1u<<reserves::list(doc).size());
}

inline void checkpoint(JsonDocument &doc,unsigned mask) {
  if (mask) {
    // Older firmware cannot safely retry a pending batch as one token.
    doc["version"]=3;
    doc["batchMask"]=mask;
  } else {
    doc.remove("batchMask");
    if (doc["version"]==3) doc["version"]=2;
  }
}

// Called only after the replacement has been verified. Delete in reverse so
// skipped tokens retain their original order, then save with the new active.
inline bool consume(JsonDocument &doc,unsigned mask) {
  if (!mask) return true;
  unsigned saved=0;
  if (!restore(doc,saved) || saved!=mask) return false;
  auto queue=doc["reserves"].as<JsonArray>();
  for (size_t i=queue.size(); i>0; --i)
    if (mask & (1u<<(i-1))) queue.remove(i-1);
  checkpoint(doc,0);
  return true;
}
}
