#pragma once
#include "qr_contract.h"
#include "funding.h"
#include <qrcode.h>

namespace topup {
inline bool create(JsonDocument &job,JsonDocument &reply) {
  if (!funding::call("/info",reply) || !offered(reply["funding"])) return false;
  reply.clear();
  job["secret"]=device::randomId();
  job["create"]=device::randomId();
  job["retry"]=device::randomId();
  if (job.overflowed() || !contract::hexKey(job["secret"]) ||
      !contract::hexKey(job["create"]) || !contract::hexKey(job["retry"])) return false;
  auto raw=giveaway::unhex(job["secret"]);
  String hash=nearby::fingerprint((const uint8_t*)raw.data(),raw.size(),32);
  hash.toLowerCase();
  if (raw.size()!=32 || !contract::hexKey(hash.c_str())) return false;
  JsonDocument body;
  body["unit"]=giveaway::unit;
  body["keyset_id"]=giveaway::keyset;
  body["amount"]=1;
  body["claim_hash"]=hash;
  if (!funding::call(quotePath,reply,&body,job["create"]) ||
      state(reply.as<JsonVariantConst>(),JsonVariantConst())!=State::Waiting ||
      reply["expires"].as<int64_t>()<=time(nullptr)+10) return false;
  job["quote"].set(reply["quote"]);
  job["expires"].set(reply["expires"]);
  return !job.overflowed() && pending(job.as<JsonVariantConst>());
}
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

bool rendered=false;
inline void paint(esp_qrcode_handle_t qr) {
  int n=esp_qrcode_get_size(qr),scale=272/(n+8);
  if (scale<3 || n<21) return;
  int start=(272-scale*n)/2;
  panel::epd.fillScreen(GxEPD_WHITE);
  for (int y=0;y<n;++y) for (int x=0;x<n;++x)
    if (esp_qrcode_get_module(qr,x,y))
      panel::epd.fillRect(start+scale*x,start+scale*y,scale,scale,GxEPD_BLACK);
  rendered=true;
}
inline bool showCode(const char *code,time_t expires) {
  esp_qrcode_config_t cfg={paint,16,ESP_QRCODE_ECC_LOW};
  rendered=false;
  if (esp_qrcode_generate(&cfg,code)!=ESP_OK || !rendered) return false;
  panel::label(286,22,2,"SMARTTHING   /   CLEAR BRAZIL");
  panel::label(286,66,4,"1 Inference Credit");
  panel::label(286,132,3,"Scan with OakGate");
  panel::label(286,174,2,"Approve once. Wait for confirmation.");
  char until[32];
  tm t;
  gmtime_r(&expires,&t);
  strftime(until,sizeof(until),"Expires %H:%M:%S UTC", &t);
  panel::label(286,230,2,until);
  panel::label(632,230,2,"EXIT  Hide");
  panel::present();
  return true;
}
}
