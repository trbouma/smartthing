#pragma once
#include "qr_contract.h"
#include <mbedtls/base64.h>
namespace topup {
inline bool validCode(const char *code,const char *ref) {
  if (!code || strncmp(code,"creqA",5) || strlen(code)!=365 ||
      strspn(code+5,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_=")!=360) return false;
  String b64(code+5);
  b64.replace('-','+');
  b64.replace('_','/');
  uint8_t bytes[272];
  size_t size=0;
  return !mbedtls_base64_decode(bytes,sizeof(bytes),&size,
    (const uint8_t*)b64.c_str(),b64.length()) && requestBytes(bytes,size,ref);
}

}
