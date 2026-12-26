#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <mbedtls/base64.h>
#include <mbedtls/gcm.h>
#include <nvs_flash.h>
#include <vector>
#include "credit.h"
#include "session_envelope.h"

namespace device {
inline bool validToken(const char *t,int amount,std::set<std::string> *held=nullptr) {
  if (!t || strncmp(t,"cashuB",6) || strlen(t)>8192 || amount<1 || amount>credit::maxTender) return false;
  String encoded(t+6);
  encoded.replace('-','+');
  encoded.replace('_','/');
  while (encoded.length()%4) if (!encoded.concat('=')) return false;
  std::vector<uint8_t> buf(encoded.length());
  size_t n=0;
  if (mbedtls_base64_decode(buf.data(),buf.size(),&n,
      (const uint8_t*)encoded.c_str(),encoded.length()) || !n) return false;
  credit::Reader reader{buf.data(),buf.data()+n};
  return reader.validate(amount,held);
}

inline String randomId() {
  uint8_t random[32];
  esp_fill_random(random,sizeof(random));
  char hex[65];
  for (int i=0;i<32;i++) snprintf(hex+2*i,3,"%02x",random[i]);
  return String(hex);
}

// NVS updates one blob at a time. The local key makes automatic boot possible.
// This is not a hardware-backed secret: someone who can dump flash can read it.
class Store {
  nvs_handle_t handle=0;
  uint8_t secret[32]={};
  static constexpr int overhead=12+16; // 96-bit nonce then authentication tag
  static constexpr size_t maxSize=24576;
  bool crypt(bool seal, uint8_t *blob, uint8_t *plain, size_t len) {
    mbedtls_gcm_context ctx;
    mbedtls_gcm_init(&ctx);
    int rc=mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,secret,256);
    if (!rc && seal) {
      esp_fill_random(blob,12);
      rc=mbedtls_gcm_crypt_and_tag(&ctx,MBEDTLS_GCM_ENCRYPT,len,blob,12,
          nullptr,0,plain,blob+overhead,16,blob+12);
    } else if (!rc) {
      rc=mbedtls_gcm_auth_decrypt(&ctx,len,blob,12,nullptr,0,blob+12,16,
          blob+overhead,plain);
    }
    mbedtls_gcm_free(&ctx);
    return rc==0;
  }
  bool read(String &plain) {
    size_t n=0;
    if (nvs_get_blob(handle,"session",nullptr,&n)!=ESP_OK || n<=overhead || n>maxSize) return false;
    std::vector<uint8_t> blob(n),data(n);
    if (nvs_get_blob(handle,"session",blob.data(),&n)!=ESP_OK ||
        !crypt(false,blob.data(),data.data(),n-overhead)) return false;
    data[n-overhead]=0;
    plain=(const char*)data.data();
    return plain.length()==n-overhead;
  }
  bool encode(const JsonDocument &session,String &plain) {
    if (session.overflowed()) return false;
#ifdef SMARTTHING_CROWPANEL
    if (!session["qrFunding"].isUnbound() || !session["float"].isUnbound() || !session["dailyPending"].isUnbound() || !session["gdeltPending"].isUnbound())
      return protectedSession(session,plain);
#endif
    return serializeJson(session,plain)==measureJson(session);
  }
 public:
  // Retrieve only network settings from the standard app. Never initialize
  // or update the source namespace, and never return the password over USB.
  bool savedNetwork(JsonDocument &network) {
    if (nvs_open_from_partition("smart","why",NVS_READONLY,&handle)!=ESP_OK) return false;
    size_t size=sizeof(secret);
    JsonDocument filter;
    filter["ssid"]=true;
    filter["password"]=true;
    String plain;
    bool ok=nvs_get_blob(handle,"localkey",secret,&size)==ESP_OK && size==sizeof(secret) &&
      read(plain) && !filter.overflowed() &&
      !deserializeJson(network,plain,DeserializationOption::Filter(filter)) &&
      network["ssid"].is<const char*>() && network["password"].is<const char*>();
    nvs_close(handle);
    handle=0;
    return ok;
  }
  bool begin(JsonDocument &session,const char *storageName="why") {
    if (nvs_flash_init_partition("smart")!=ESP_OK ||
        nvs_open_from_partition("smart",storageName,NVS_READWRITE,&handle)!=ESP_OK) return false;
    size_t size=sizeof(secret);
    auto result=nvs_get_blob(handle,"localkey",secret,&size);
    size_t n=0;
    auto exists=nvs_get_blob(handle,"session",nullptr,&n);
    if (result==ESP_ERR_NVS_NOT_FOUND && exists==ESP_ERR_NVS_NOT_FOUND) {
      esp_fill_random(secret,sizeof(secret));
      if (nvs_set_blob(handle,"localkey",secret,sizeof(secret))!=ESP_OK ||
          nvs_commit(handle)!=ESP_OK) return false;
    } else if (result!=ESP_OK || size!=sizeof(secret)) return false;
    if (exists==ESP_ERR_NVS_NOT_FOUND) {
      session["version"]=1;
      session["phase"]="empty";
      session["slot"]=randomId();
      return save(session);
    }
    String plain;
    if (exists!=ESP_OK || !read(plain) || deserializeJson(session,plain) ||
        !session["qrFunding"].isUnbound() || !session["float"].isUnbound() || !session["dailyPending"].isUnbound() || !session["gdeltPending"].isUnbound()) return false;
#ifdef SMARTTHING_CROWPANEL
    if (!unwrapSession(session)) return false;
#endif
    return
           (session["version"]==1 || session["version"]==2 || session["version"]==3) && !session.overflowed();
  }
  // Preserve the previous authenticated ciphertext before changing session.
  // If either commit is interrupted, the primary blob remains old or new.
  bool archivePending(const JsonDocument &session) {
    String current,expected;
    if (session["phase"]!="pending" || session.overflowed() ||
        !encode(session,expected) ||
        !read(current) || current!=expected) return false;
    size_t n=0;
    if (nvs_get_blob(handle,"session",nullptr,&n)!=ESP_OK || n>maxSize || n<=overhead) return false;
    std::vector<uint8_t> blob(n),check(n);
    if (nvs_get_blob(handle,"session",blob.data(),&n)!=ESP_OK ||
        nvs_set_blob(handle,"rejected",blob.data(),n)!=ESP_OK ||
        nvs_commit(handle)!=ESP_OK) return false;
    return nvs_get_blob(handle,"rejected",check.data(),&n)==ESP_OK && blob==check;
  }
#ifdef SMARTTHING_CROWPANEL
  // Only public display text goes here. Never write the payment envelope.
  // Stage the inactive slot before the journal atomically selects it with change.
  bool readCards(bool slot,JsonDocument &cards) {
    size_t n=0;
    const char *name=slot?"cards1":"cards0";
    if (nvs_get_blob(handle,name,nullptr,&n)!=ESP_OK || !n || n>12288) return false;
    std::vector<uint8_t> buf(n);
    return nvs_get_blob(handle,name,buf.data(),&n)==ESP_OK &&
      !deserializeJson(cards,buf.data(),n) && !cards.overflowed();
  }
  bool stageCards(bool slot,JsonArrayConst cards) {
    String text;
    if (serializeJson(cards,text)!=measureJson(cards) || text.length()>12288) return false;
    if (nvs_set_blob(handle,slot?"cards1":"cards0",text.c_str(),text.length())!=ESP_OK ||
        nvs_commit(handle)!=ESP_OK) return false;
    JsonDocument check;
    return readCards(slot,check) && check.as<JsonArrayConst>()==cards;
  }
#endif
  bool forgetArchive() {
    esp_err_t rc=nvs_erase_key(handle,"rejected");
    return rc==ESP_ERR_NVS_NOT_FOUND || (rc==ESP_OK && nvs_commit(handle)==ESP_OK);
  }
  bool save(const JsonDocument &session) {
    if (session.overflowed()) return false;
    String plain,check;
    if (!encode(session,plain)) return false;
    size_t len=plain.length();
    if (!len || len+overhead>maxSize) return false;
    std::vector<uint8_t> blob(len+overhead);
    return crypt(true,blob.data(),(uint8_t*)plain.c_str(),len) &&
      nvs_set_blob(handle,"session",blob.data(),blob.size())==ESP_OK &&
      nvs_commit(handle)==ESP_OK && read(check) && check==plain;
  }
};
}
