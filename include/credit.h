#pragma once
#include "credit_limits.h"
#include <cstring>
#include <cstdint>
#include <string>
#include <set>

// Narrow reader for Cashu V4's definite-length, single-keyset Clear profile.
// This validates identity and denomination. The mint determines spendability.
namespace credit {
struct Reader {
  const uint8_t *p,*end;
  bool size(uint8_t type, unsigned &n) {
    if (p==end || (*p>>5)!=type) return false;
    unsigned a=*p++ & 31;
    if (a<24) { n=a; return true; }
    if (a>25 || unsigned(end-p)<a-23) return false;
    n=*p++;
    if (a==25) n=n*256+*p++;
    return true;
  }
  bool field(uint8_t type, std::string &s) {
    unsigned n;
    if (!size(type,n) || n>unsigned(end-p)) return false;
    s.assign(reinterpret_cast<const char*>(p),n);
    p+=n;
    return true;
  }
  bool fields(unsigned &n) { return size(5,n) && n>0 && n<=8; }
  bool proof(std::set<std::string> &secrets, unsigned &total) {
    unsigned n,a=0;
    std::string k,s,c;
    std::set<std::string> keys;
    if (!fields(n)) return false;
    while (n--) {
      if (!field(3,k) || !keys.insert(k).second) return false;
      if (k=="a") { if (!size(0,a) || !a || a>maxTender || (a&(a-1))) return false; }
      else if (k=="s") { if (!field(3,s)) return false; }
      else if (k=="c") { if (!field(2,c)) return false; }
      else if (k=="d") { // Optional DLEQ data. No local signature verification.
        unsigned count;
        std::string name,value;
        if (!fields(count)) return false;
        while (count--) if (!field(3,name) || !field(2,value)) return false;
      } else return false;
    }
    auto pos=s.find_first_not_of(" \t\r\n");
    if (!a || s.size()>512 || pos==std::string::npos || s[pos]=='[' || s[pos]=='{' ||
        !secrets.insert(s).second || c.size()!=33 || (c[0]!=2 && c[0]!=3)) return false;
    total+=a;
    return total<=maxTender;
  }
  bool group(unsigned &total,std::set<std::string> &secrets) {
    unsigned n,len;
    if (!size(4,len) || len!=1 || !fields(n) || n!=2) return false;
    bool id=false;
    while (n--) {
      std::string k,v;
      if (!field(3,k)) return false;
      if (k=="i" && !id) {
        if (!field(2,v) || v.size()!=33) return false;
        static const char hex[]="0123456789abcdef";
        std::string encoded;
        for (unsigned char b:v) { encoded+=hex[b>>4]; encoded+=hex[b&15]; }
        id=encoded=="01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7";
      } else if (k=="p" && !total) {
        if (!size(4,len) || !len || len>100) return false;
        while (len--) if (!proof(secrets,total)) return false;
      } else return false;
    }
    return id && total>0;
  }
  bool validate(unsigned expected, std::set<std::string> *held=nullptr) {
    std::set<std::string> local;
    unsigned n,total=0;
    std::string k,mint,unit,memo;
    std::set<std::string> keys;
    if (!fields(n)) return false;
    while (n--) {
      if (!field(3,k) || !keys.insert(k).second) return false;
      if (k=="m") { if (!field(3,mint)) return false; }
      else if (k=="u") { if (!field(3,unit)) return false; }
      else if (k=="d") { if (!field(3,memo)) return false; }
      else if (k=="t") { if (!group(total,held?*held:local)) return false; }
      else return false;
    }
    return p==end && mint=="https://brazil-mint.safebox.dev" &&
           unit=="cmu-008057f10479383f" && total && total==expected;
  }
};
}
