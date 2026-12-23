#pragma once
#include "credit_limits.h"
#include <string>
#include <cstdint>

namespace refill {
constexpr size_t overhead=65+12+16+16+1; // public key, IV, GCM tag, receipt, amount
struct Frame {
  std::string bytes;
  size_t expected=0;
  bool invalid=false;
  bool complete() const { return !invalid && expected && bytes.size()==expected; }
  void append(const std::string &part) {
    if (invalid || complete()) return;
    if (!expected) {
      if (part.size()!=2) { invalid=true; return; }
      expected=uint8_t(part[0])*256u+uint8_t(part[1]);
      invalid=expected<=overhead || expected>overhead+8192;
      return;
    }
    if (part.empty() || bytes.size()+part.size()>expected) { invalid=true; return; }
    bytes+=part;
  }
};
inline bool available(bool local,bool idle) { return local && idle; }
}
