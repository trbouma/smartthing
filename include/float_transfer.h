#pragma once
#include "float_policy.h"
#include "nearby.h"
#include "gateway.h"


namespace giveaway {
inline std::string hex(const uint8_t *p,size_t n) {
  const char *digits="0123456789abcdef";
  std::string out;
  for (size_t i=0;i<n;i++) { out+=digits[p[i]>>4]; out+=digits[p[i]&15]; }
  return out;
}
inline std::string unhex(const char *s) {
  std::string out;
  if (!s || strlen(s)%2 || strspn(s,"0123456789abcdef")!=strlen(s)) return out;
  for (;*s;s+=2) { char pair[]={s[0],s[1],0}; out+=char(strtol(pair,nullptr,16)); }
  return out;
}
inline bool restore(const JsonDocument &d,std::set<std::string> &secrets) {
  auto f=d["float"];
  if (f.isUnbound()) return true;
  if (!configured(f) || d["mode"]!="chatterbox") return false;
  if (pending(d)) return d["phase"]=="answer" && d["amount"]>1 &&
    contract::hexKey(f["retry"]) && !available(d) && !held(d);
  if (available(d) && (!device::validToken(f["note"],1,&secrets) ||
      strlen(f["note"].as<const char*>())>maxNote)) return false;
  if (!held(d)) return f["recipient"].isUnbound();
  return available(d) && unhex(f["recipient"]).size()==81 &&
    unhex(f["packet"]).size()==93+strlen(f["note"].as<const char*>());
}
inline bool request(const char *url,JsonDocument &response,const JsonDocument *data=nullptr,
                    const char *retry=nullptr) {
  String body;
  if (data && (data->overflowed() || serializeJson(*data,body)!=measureJson(*data))) return false;
  if (!gateway::connect()) return false;
  WiFiClientSecure tls;
  tls.setCACert(rootCA);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(10000);
  http.setTimeout(15000);
  http.useHTTP10(true);
  if (!http.begin(tls,url)) return false;
  if (retry) http.addHeader("Idempotency-Key",retry);
  if (data) http.addHeader("Content-Type","application/json");
  int status=data?http.POST(body):http.GET();
  bool ok=status==200 && http.getSize()>0 && http.getSize()<=32768 &&
    !deserializeJson(response,http.getStream()) && !response.overflowed();
  http.end();
  return ok;
}
inline bool confirmed(const JsonDocument &d) {
  auto bytes=unhex(d["float"]["packet"]);
  JsonDocument body,result;
  body["ticket"]=std::string(d["float"]["recipient"].as<const char*>(),32);
  body["digest"]=nearby::fingerprint((const uint8_t*)bytes.data(),bytes.size(),32);
  return request("https://oakgate.safebox.dev/float/receipt",result,&body) &&
    result["confirmed"].is<bool>() && result["confirmed"]==true;
}
// The input remains the active token until both replacements are durable.
// A split in doubt blocks every other use of that input.
enum class Result { Saved, Retry, Storage };
inline Result prepare(JsonDocument &d,device::Store &store) {
  if (!pending(d)) {
    if (!eligible(d)) return Result::Saved;
    if (!available(d)) {
      JsonDocument info;
      if (measureJson(d)>19000 ||
          !request("https://brazil-mint.safebox.dev/v1/info",info) ||
          !supported(info,d["amount"])) return Result::Saved;
      d["float"]["retry"]=device::randomId();
      if (!contract::hexKey(d["float"]["retry"]) || !store.save(d)) return Result::Storage;
    }
  }
  if (pending(d)) {
    JsonDocument body,result;
    body["token"]=d["token"];
    body["amount"]=1;
    if (!request("https://brazil-mint.safebox.dev/v1/token/split",result,&body,d["float"]["retry"]))
      return Result::Retry;
    std::set<std::string> secrets;
    auto valid=[&](const char *t,int n){return device::validToken(t,n,&secrets);};
    if (!valid(d["token"],d["amount"])) return Result::Storage;
    for (auto r:reserves::list(d)) if (!valid(r["token"],r["amount"])) return Result::Storage;
    JsonDocument next;
    if (!next.set(d)) return Result::Storage;
    if (!finish(next,result,valid)) return next.overflowed()?Result::Storage:Result::Retry;
    d=std::move(next);
  }
  d["float"]["turn"]=d["key"];
  return offered(d) && store.save(d)?Result::Saved:Result::Storage;
}

// The phone writes a public OakGate ticket. Only the main loop touches NVS.
// The read callback sees immutable ciphertext after the durable reservation.
constexpr char service[]="6bb36f70-2d45-464a-b3b7-33291d7bb960";
uint8_t target[81],pub[65],packet[512];
size_t length=0;
std::atomic<bool> ready{false},published{false},readOnce{false},invalid{false};
bool active=false,matching=false;
uint32_t started=0;
class Ticket : public BLECharacteristicCallbacks {
  size_t used=0;
  void onWrite(BLECharacteristic *c) override {
    if (ready || invalid) return;
    auto bytes=c->getValue();
    if (bytes.empty() || bytes.size()>81-used) { invalid=true; return; }
    memcpy(target+used,bytes.data(),bytes.size());
    used+=bytes.size();
    if (used==81) ready=true;
  }
};
class Delivery : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic *c) override {
    if (published) { c->setValue(packet,length); readOnce=true; }
    else c->setValue("wait");
  }
};
inline bool begin(const JsonDocument &d) {
  BLEDevice::init("SmartThing");  // Enable radio entropy before generating the sender key.
  if (held(d)) {
    auto saved=unhex(d["float"]["packet"]);
    length=saved.size();
    if (length<=93 || length>sizeof(packet)) return false;
    memcpy(packet,saved.data(),length);
    memcpy(pub,packet,65);
  } else {
    auto &k=nearby::local;
    mbedtls_ecp_keypair_init(&k);
    size_t n=0;
    if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,&k,nearby::rng,nullptr) ||
        mbedtls_ecp_point_write_binary(&k.grp,&k.Q,MBEDTLS_ECP_PF_UNCOMPRESSED,&n,pub,65) || n!=65)
      return false;
  }
  auto server=BLEDevice::createServer();
  auto svc=server?server->createService(service):nullptr;
  if (!svc) return false;
  svc->createCharacteristic("6bb36f70-2d45-464a-b3b7-33291d7bb961",BLECharacteristic::PROPERTY_READ)->setValue(pub,65);
  svc->createCharacteristic("6bb36f70-2d45-464a-b3b7-33291d7bb962",BLECharacteristic::PROPERTY_WRITE)->setCallbacks(new Ticket);
  svc->createCharacteristic("6bb36f70-2d45-464a-b3b7-33291d7bb963",BLECharacteristic::PROPERTY_READ)->setCallbacks(new Delivery);
  svc->start();
  BLEAdvertisementData data;
  data.setFlags(0x06);
  data.setCompleteServices(BLEUUID(service));
  auto ad=BLEDevice::getAdvertising();
  ad->setAdvertisementData(data);
  ad->start();
  started=millis();
  return active=true;
}
inline std::string binding() {
  return std::string((const char*)target,81)+std::string((const char*)pub,65);
}
inline bool seal(const char *note) {
  const size_t n=strlen(note);
  if (n>maxNote || target[16]!=4) return false;
  auto &k=nearby::local;
  mbedtls_ecp_point peer;
  mbedtls_mpi z;
  mbedtls_gcm_context aes;
  mbedtls_ecp_point_init(&peer);
  mbedtls_mpi_init(&z);
  mbedtls_gcm_init(&aes);
  uint8_t shared[32]={},key[32]={},prk[32]={};
  // RFC 5869 single-block expansion, as in the inbound top-up protocol.
  auto sha=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  const uint8_t info[]="SmartThing float v1\x01";
  auto aad=binding();
  memcpy(packet,pub,65);
  esp_fill_random(packet+65,12);
  length=n+93;
  bool ok=!mbedtls_ecp_point_read_binary(&k.grp,&peer,target+16,65) &&
    !mbedtls_ecp_check_pubkey(&k.grp,&peer) &&
    !mbedtls_ecdh_compute_shared(&k.grp,&z,&peer,&k.d,nearby::rng,nullptr) &&
    !mbedtls_mpi_write_binary(&z,shared,32) &&
    !mbedtls_md_hmac(sha,target,81,shared,32,prk) &&
    !mbedtls_md_hmac(sha,prk,32,info,sizeof(info)-1,key) &&
    !mbedtls_gcm_setkey(&aes,MBEDTLS_CIPHER_ID_AES,key,256) &&
    !mbedtls_gcm_crypt_and_tag(&aes,MBEDTLS_GCM_ENCRYPT,n,packet+65,12,
      (const uint8_t*)aad.data(),aad.size(),(const uint8_t*)note,packet+77,16,packet+77+n);
  mbedtls_gcm_free(&aes);
  mbedtls_ecp_point_free(&peer);
  mbedtls_mpi_free(&z);
  mbedtls_ecp_keypair_free(&k);
  mbedtls_platform_zeroize(shared,32);
  mbedtls_platform_zeroize(key,32);
  mbedtls_platform_zeroize(prk,32);
  return ok;
}
}
