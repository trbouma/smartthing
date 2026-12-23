#pragma once
#include "refill.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <mbedtls/ecdh.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include <atomic>
#include <mbedtls/platform_util.h>

namespace nearby {
constexpr char service[]="6bb36f70-2d45-464a-b3b7-33291d7bb950";
constexpr char identity[]="6bb36f70-2d45-464a-b3b7-33291d7bb951";
constexpr char upload[]="6bb36f70-2d45-464a-b3b7-33291d7bb952";
constexpr char status[]="6bb36f70-2d45-464a-b3b7-33291d7bb953";
constexpr char context[]="SmartThing refill v1\x01";
mbedtls_ecp_keypair local;
refill::Frame frame;
uint8_t pub[65],receipt[16];
std::atomic<bool> finished{false},saved{false};
String code, incoming;
int amount=0;
uint32_t started=0;
bool active=false,confirmed=false;
int rng(void*,uint8_t *out,size_t n) { esp_fill_random(out,n); return 0; }

String fingerprint(const uint8_t *bytes,size_t length,int count) {
  uint8_t digest[32];
  if (mbedtls_sha256_ret(bytes,length,digest,0)) return "";
  char hex[65];
  for (int i=0;i<count;++i) snprintf(hex+2*i,3,"%02X",digest[i]);
  return String(hex);
}

class Receiver : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    if (finished.load()) return;
    frame.append(c->getValue());
    if (frame.complete() || frame.invalid) finished.store(true);
  }
};
class Receipt : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic *c) override {
    if (saved.load()) c->setValue(receipt,sizeof(receipt));
    else c->setValue("wait");
  }
};

// A fresh P-256 key is displayed for this receive window only. The phone
// checks the fingerprint before releasing a bearer token over untrusted BLE.
bool begin() {
  mbedtls_ecp_keypair_init(&local);
  size_t n=0;
  if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,&local,rng,nullptr) ||
      mbedtls_ecp_point_write_binary(&local.grp,&local.Q,MBEDTLS_ECP_PF_UNCOMPRESSED,
                                    &n,pub,sizeof(pub)) || n!=65) return false;
  code=fingerprint(pub,65,8);
  if (code.length()!=16) return false;
  BLEDevice::init("SmartThing");
  BLEServer *server=BLEDevice::createServer();
  if (!server) return false;
  auto svc=server->createService(service);
  if (!svc) return false;
  svc->createCharacteristic(identity,BLECharacteristic::PROPERTY_READ)->setValue(pub,65);
  svc->createCharacteristic(upload,BLECharacteristic::PROPERTY_WRITE)->setCallbacks(new Receiver);
  svc->createCharacteristic(status,BLECharacteristic::PROPERTY_READ)->setCallbacks(new Receipt);
  svc->start();
  auto ad=BLEDevice::getAdvertising();
  BLEAdvertisementData data;
  data.setFlags(0x06);
  data.setCompleteServices(BLEUUID(service));
  ad->setAdvertisementData(data);
  ad->start();
  started=millis();
  return active=true;
}

bool open() {
  if (!frame.complete()) return false;
  auto packet=(const uint8_t*)frame.bytes.data();
  size_t size=frame.expected-65-12-16;
  std::vector<uint8_t> plain(size+1);
  uint8_t shared[32]={},key[32]={},prk[32]={};
  auto sha=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_ecp_point peer;
  mbedtls_mpi z;
  mbedtls_gcm_context aes;
  mbedtls_ecp_point_init(&peer);
  mbedtls_mpi_init(&z);
  mbedtls_gcm_init(&aes);
  bool ok=packet[0]==4 &&
    !mbedtls_ecp_point_read_binary(&local.grp,&peer,packet,65) &&
    !mbedtls_ecp_check_pubkey(&local.grp,&peer) &&
    !mbedtls_ecdh_compute_shared(&local.grp,&z,&peer,&local.d,rng,nullptr) &&
    !mbedtls_mpi_write_binary(&z,shared,32) &&
    // RFC 5869 extract and one 32-byte expand block.
    !mbedtls_md_hmac(sha,pub,65,shared,32,prk) &&
    !mbedtls_md_hmac(sha,prk,32,
                  (const uint8_t*)context,sizeof(context)-1,key) &&
    !mbedtls_gcm_setkey(&aes,MBEDTLS_CIPHER_ID_AES,key,256) &&
    !mbedtls_gcm_auth_decrypt(&aes,size,packet+65,12,packet,65,packet+77+size,16,
                               packet+77,plain.data());
  mbedtls_gcm_free(&aes);
  mbedtls_ecp_point_free(&peer);
  mbedtls_mpi_free(&z);
  mbedtls_ecp_keypair_free(&local);
  mbedtls_platform_zeroize(shared,32);
  mbedtls_platform_zeroize(prk,32);
  mbedtls_platform_zeroize(key,32);
  if (!ok) return false;
  amount=plain[16];
  if (!credit::topUp(amount)) return false;
  incoming=(const char*)plain.data()+17;
  memcpy(receipt,plain.data(),16);
  return incoming.length()==size-17 && device::validToken(incoming.c_str(),amount);
}
}
