#pragma once
#include <BLEDevice.h>
#include <BLEServer.h>
#include <atomic>
#include <mbedtls/sha256.h>
#include "pos_contract.h"

// V1 is a single fixed Clear Brazil payment profile, distinct from refill
// and Float. One default-MTU read carries only the public quote and expiry.
namespace posble {
constexpr char service[]="6bb36f70-2d45-464a-b3b7-33291d7bb970";
constexpr char characteristic[]="6bb36f70-2d45-464a-b3b7-33291d7bb971";
BLEServer *server=nullptr;
BLEAdvertising *advert=nullptr;
std::atomic<bool> restart{false};
portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
pos::PublicRequest current{};
bool active=false;
char match[9]={};

class Link : public BLEServerCallbacks {
  void onDisconnect(BLEServer *) override { restart=true; }
} linkEvents;

class Reader : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic *c) override {
    portENTER_CRITICAL(&guard);
    auto snapshot=current;
    portEXIT_CRITICAL(&guard);
    if (snapshot.live(time(nullptr))) c->setValue(snapshot.bytes,sizeof(snapshot.bytes));
    else c->setValue(std::string());
  }
} reader;

inline bool registerSweep();
bool sweepSupported=false;
inline bool init() {
  if (server) return advert!=nullptr;
  BLEDevice::init("SmartThing POS");
  server=BLEDevice::createServer();
  if (!server) return false;
  server->setCallbacks(&linkEvents);
  auto svc=server->createService(service);
  if (!svc) return false;
  auto value=svc->createCharacteristic(characteristic,BLECharacteristic::PROPERTY_READ);
  if (!value) return false;
  value->setCallbacks(&reader);
  svc->start();
  sweepSupported=registerSweep();
  advert=BLEDevice::getAdvertising();
  return advert!=nullptr;
}
inline void advertise(const char *uuid) {
  BLEAdvertisementData data;
  data.setFlags(0x06);
  data.setCompleteServices(BLEUUID(uuid));
  advert->setAdvertisementData(data);
  advert->start();
}

inline void stop() {
  if (!active) return;
  active=false;
  portENTER_CRITICAL(&guard);
  current={};
  portEXIT_CRITICAL(&guard);
  advert->stop();
  if (server->getConnectedCount()) server->disconnect(server->getConnId());
}
inline void tick() {
  if (active && restart.exchange(false) && !server->getConnectedCount()) advert->start();
}
// Caller has already verified the entire canonical QR against this quote.
inline void offer(JsonVariantConst job,const char *code) {
  pos::PublicRequest next{};
  uint8_t digest[32];
  if (!next.set(job["quote"],job["expires"].as<int64_t>(),time(nullptr)) ||
      mbedtls_sha256_ret((const uint8_t*)code,strlen(code),digest,0) || !init()) return;
  for (int i=0;i<4;i++) snprintf(match+2*i,3,"%02X",digest[i]);
  portENTER_CRITICAL(&guard);
  current=next;
  portEXIT_CRITICAL(&guard);
  restart=false;
  active=true;
  advertise(service);
}
}
