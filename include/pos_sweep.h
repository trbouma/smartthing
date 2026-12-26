#pragma once
#include "pos_ble.h"
#include "proof_id.h"
#include <mbedtls/ecdh.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/md.h>
#include <vector>

// Share OakGate's collection service. A 66-byte identity (point + count)
// distinguishes POS from the 65-byte Float. Older wallets abort before sending.
namespace sweep {
constexpr char service[]="6bb36f70-2d45-464a-b3b7-33291d7bb960";
mbedtls_ecp_keypair local;
uint8_t pub[66],target[81];
size_t used=0,offset=0;
bool enabled=false,published=false;
std::atomic<bool> ticket{false},invalid{false};
std::atomic<uint32_t> lastRead{0};
std::vector<uint8_t> envelope;
BLECharacteristic *identity=nullptr;
int rng(void*,uint8_t *out,size_t n) { esp_fill_random(out,n); return 0; }

class Ticket : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    auto part=c->getValue();
    portENTER_CRITICAL(&posble::guard);
    if (enabled && !ticket && !invalid) {
      if (part.empty() || part.size()>sizeof(target)-used) invalid=true;
      else {
        memcpy(target+used,part.data(),part.size());
        used+=part.size();
        if (used==sizeof(target)) ticket=true;
      }
    }
    portEXIT_CRITICAL(&posble::guard);
  }
};
class Delivery : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic *c) override {
    uint8_t frame[pos::chunk+4];
    size_t n=0;
    portENTER_CRITICAL(&posble::guard);
    if (published && offset<envelope.size()) {
      n=pos::frame(envelope.data(),envelope.size(),offset,frame);
      offset+=n;
      if (offset==envelope.size()) lastRead=millis();
    }
    portEXIT_CRITICAL(&posble::guard);
    if (n) c->setValue(frame,4+n);
    else c->setValue("wait");
  }
};
inline void stop() {
  portENTER_CRITICAL(&posble::guard);
  enabled=published=false;
  used=offset=0;
  ticket=false; lastRead=0; invalid=false;
  portEXIT_CRITICAL(&posble::guard);
  std::vector<uint8_t>().swap(envelope);
  mbedtls_ecp_keypair_free(&local);
  if (!posble::advert) return;
  posble::advert->stop();
  if (posble::server->getConnectedCount()) posble::server->disconnect(posble::server->getConnId());
}
inline bool begin(size_t count) {
  if (!count || count>pos::capacity || !posble::init() || !posble::sweepSupported ||
      posble::server->getConnectedCount()) return false;
  mbedtls_ecp_keypair_init(&local);
  size_t n=0;
  if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,&local,rng,nullptr) ||
      mbedtls_ecp_point_write_binary(&local.grp,&local.Q,MBEDTLS_ECP_PF_UNCOMPRESSED,&n,pub,65) || n!=65) {
    mbedtls_ecp_keypair_free(&local);
    return false;
  }
  pub[65]=count;
  identity->setValue(pub,66);
  posble::restart=false;
  portENTER_CRITICAL(&posble::guard);
  enabled=true;
  portEXIT_CRITICAL(&posble::guard);
  posble::advertise(service);
  return true;
}
inline std::string binding() {
  return std::string((const char*)target,81)+std::string((const char*)pub,65)+"S"+char(pub[65]);
}
inline std::string hash(const std::string &s) {
  uint8_t digest[32];
  if (mbedtls_sha256_ret((const uint8_t*)s.data(),s.size(),digest,0)) return {};
  char out[65];
  for (int i=0;i<32;++i) snprintf(out+2*i,3,"%02x",digest[i]);
  return out;
}
inline std::string recipient() { return hash(std::string((const char*)target,81)); }

// Only publish after the device has committed the recipient binding.
inline void publish() {
  portENTER_CRITICAL(&posble::guard);
  published=true;
  portEXIT_CRITICAL(&posble::guard);
}
inline bool seal(const JsonDocument &d) {
  if (!ticket || target[16]!=4 || d["tokens"].size()!=pub[65]) return false;
  std::string text;
  text.reserve(measureJson(d["tokens"]));
  for (JsonVariantConst t:d["tokens"].as<JsonArrayConst>()) {
    if (!text.empty()) text+=char(10);
    text+=t.as<const char*>();
  }
  const size_t n=text.size();
  envelope.resize(n+95);
  envelope[0]='S'; envelope[1]=pub[65];
  auto packet=envelope.data()+2;
  auto &k=local;
  mbedtls_ecp_point peer;
  mbedtls_mpi z;
  mbedtls_gcm_context aes;
  mbedtls_ecp_point_init(&peer);
  mbedtls_mpi_init(&z);
  mbedtls_gcm_init(&aes);
  uint8_t shared[32]={},key[32]={},prk[32]={};
  // RFC 5869 single-block expansion, as in the inbound top-up protocol.
  auto sha=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  const uint8_t info[]="SmartThing sweep v1\x01";
  auto aad=binding();
  memcpy(packet,pub,65);
  esp_fill_random(packet+65,12);
  bool ok=!mbedtls_ecp_point_read_binary(&k.grp,&peer,target+16,65) &&
    !mbedtls_ecp_check_pubkey(&k.grp,&peer) &&
    !mbedtls_ecdh_compute_shared(&k.grp,&z,&peer,&k.d,rng,nullptr) &&
    !mbedtls_mpi_write_binary(&z,shared,32) &&
    !mbedtls_md_hmac(sha,target,81,shared,32,prk) &&
    !mbedtls_md_hmac(sha,prk,32,info,sizeof(info)-1,key) &&
    !mbedtls_gcm_setkey(&aes,MBEDTLS_CIPHER_ID_AES,key,256) &&
    !mbedtls_gcm_crypt_and_tag(&aes,MBEDTLS_GCM_ENCRYPT,n,packet+65,12,
      (const uint8_t*)aad.data(),aad.size(),(const uint8_t*)text.data(),packet+77,16,packet+77+n);
  mbedtls_gcm_free(&aes);
  mbedtls_ecp_point_free(&peer);
  mbedtls_mpi_free(&z);
  mbedtls_platform_zeroize(&text[0],n);
  mbedtls_platform_zeroize(shared,32);
  mbedtls_platform_zeroize(key,32);
  mbedtls_platform_zeroize(prk,32);

  return ok;
}
}

inline bool posble::registerSweep() {
  auto svc=server->createService(sweep::service);
  if (!svc) return false;
  sweep::identity=svc->createCharacteristic("6bb36f70-2d45-464a-b3b7-33291d7bb961",BLECharacteristic::PROPERTY_READ);
  auto upload=svc->createCharacteristic("6bb36f70-2d45-464a-b3b7-33291d7bb962",BLECharacteristic::PROPERTY_WRITE);
  auto delivery=svc->createCharacteristic("6bb36f70-2d45-464a-b3b7-33291d7bb963",BLECharacteristic::PROPERTY_READ);
  if (!sweep::identity || !upload || !delivery) return false;
  upload->setCallbacks(new sweep::Ticket);
  delivery->setCallbacks(new sweep::Delivery);
  svc->start();
  return true;
}
