// Standalone, receive-only firmware. No inference client, relay or background spending.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <qrcode.h>
#include <mbedtls/sha256.h>
#include "panel.h"
#include "device_store.h"
#include "payment_code.h"
#include "pos_contract.h"
#include "pos_ble.h"
#include "trust.h"

namespace {
device::Store vault;
JsonDocument ledger;
bool ready=false,visible=false,rendered=false;
uint32_t nextPoll=0;
String last;
constexpr uint16_t green=0x8759,grey=0x9d57;

bool note(const char *t,std::set<std::string> &seen) {
  return device::validToken(t,1,&seen);
}
void center(int y,int size,uint16_t color,const String &value) {
  panel::text((368-int(value.length())*6*size)/2,y,size,color,value);
}
void page(const String &title,const String &detail,bool button=false) {
  posble::stop();
  if (last==title && !visible) return;
  last=title;
  visible=false;
  panel::wake();
  auto s=panel::screen;
  s->fillScreen(0);
  s->setTextWrap(false);
  center(32,2,green,"CLEAR BRAZIL   /   POS");
  center(97,3,0xffff,title);
  center(155,2,grey,detail);
  if (ready) {
    center(225,6,0xffff,String(ledger["tokens"].size()));
    center(292,2,grey,"Inference Credits saved");
  }
  if (button && pos::room(ledger)) {
    s->fillRoundRect(16,368,336,60,18,green);
    center(391,2,0x0883,"Request 1 credit");
  }
  s->flush();
}
void home() {
  if (!ledger["ssid"].is<const char*>()) page("Setup required","Run tools/pos.py over USB");
  else if (!pos::room(ledger)) page("Storage full","New payments paused");
  else page("Ready to receive","Tap below for a QR code",true);
}
void countdown(bool redraw=false) {
  static int previous=-1;
  int left=int(ledger["request"]["expires"].as<int64_t>()-time(nullptr));
  if (left<=0) {
    if (!redraw) page("Checking expiry","Please wait");
    return;
  }
  if (!redraw && previous==left) return;
  previous=left;
  char label[32];
  snprintf(label,sizeof(label),"1 credit  /  %d:%02d left",left/60,left%60);
  panel::screen->fillRect(0,414,368,22,0);
  center(418,2,green,label);
  if (!redraw)
    panel::display->draw16bitRGBBitmap(0,414,panel::screen->getFramebuffer()+414*368,368,22);
}
void paint(esp_qrcode_handle_t qr) {
  // 365 bytes at ECC-L fit version 12. Include four white modules per edge.
  int n=esp_qrcode_get_size(qr),scale=panel::width/(n+8);
  if (n<21 || scale<5) return;
  int width=(n+8)*scale,x=(368-width)/2,y=(448-width)/2;
  auto s=panel::screen;
  panel::wake();
  s->fillScreen(0);
  center(14,2,0xffff,posble::active?String("Bluetooth  ")+posble::match:"1 Inference Credit");
  s->fillRect(x,y,width,width,0xffff);
  for (int i=0;i<n;i++) for (int j=0;j<n;j++)
    if (esp_qrcode_get_module(qr,j,i)) s->fillRect(x+(j+4)*scale,y+(i+4)*scale,scale,scale,0);
  countdown(true);
  s->flush();
  rendered=true;
}
void block() {
  ready=false;
  page("Check storage","Keep data. Do not repay.");
}
bool save(JsonDocument &next) {
  if (!pos::valid(next,note) || !vault.save(next)) { block(); return false; }
  ledger=std::move(next);
  return true;
}
void clockAt(time_t now) {
  timeval tv={now,0};
  settimeofday(&tv,nullptr);
}
void online() {
  // USB supplies a TLS clock floor. The mint's verified HTTPS Date corrects
  // elapsed time after power loss. Never contact a third-party time service.
  time_t floor=ledger["epoch"].as<int64_t>();
  if (time(nullptr)<floor) clockAt(floor);
  WiFi.begin(ledger["ssid"].as<const char*>(),ledger["pass"].as<const char*>());
}
bool call(const String &path,JsonDocument &reply,const JsonDocument *body=nullptr,
          const char *auth=nullptr,const char *key=nullptr) {
  if (WiFi.status()!=WL_CONNECTED) { WiFi.reconnect(); return false; }
  WiFiClientSecure tls;
  tls.setCACert(rootCA);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.useHTTP10(true);
  http.setConnectTimeout(7000);
  http.setTimeout(12000);
  if (!http.begin(tls,String(giveaway::mint)+path)) return false;
  const char *headers[]={"Date"};
  http.collectHeaders(headers,1);
  if (auth) http.addHeader("Authorization",String("Bearer ")+auth);
  if (key) http.addHeader("Idempotency-Key",key);
  String payload;
  if (body) {
    if (body->overflowed() || serializeJson(*body,payload)!=measureJson(*body)) return false;
    http.addHeader("Content-Type","application/json");
  }
  int code=body?http.POST(payload):http.GET();
  bool ok=code==200 && http.getSize()>0 && http.getSize()<=4096 &&
    !deserializeJson(reply,http.getStream()) && !reply.overflowed();
  tm stamp{};
  if (ok && strptime(http.header("Date").c_str(),"%a, %d %b %Y %H:%M:%S GMT",&stamp)) {
    time_t now=mktime(&stamp);
    if (now>=ledger["epoch"].as<int64_t>()) clockAt(now);
  }
  http.end();
  return ok;
}
String verifier(const char *hex) {
  uint8_t raw[32],digest[32];
  for(int i=0;i<32;++i) {
    char pair[]={hex[2*i],hex[2*i+1],0};
    raw[i]=strtoul(pair,nullptr,16);
  }
  if (mbedtls_sha256_ret(raw,32,digest,0)) return "";
  char out[65];
  for(int i=0;i<32;++i) snprintf(out+2*i,3,"%02x",digest[i]);
  return String(out);
}
void start() {
  JsonDocument next;
  if (!next.set(ledger)) return block();
  next["request"]["key"]=device::randomId();
  next["request"]["secret"]=device::randomId();
  if (save(next)) { page("Preparing QR","One Inference Credit"); nextPoll=millis(); }
}
void step() {
  JsonDocument result,body,next;
  auto job=ledger["request"].as<JsonVariantConst>();
  const char *secret=job["secret"];
  if (pos::creating(job)) {
    body["unit"]=giveaway::unit;
    body["keyset_id"]=giveaway::keyset;
    body["amount"]=1;
    body["claim_hash"]=verifier(secret);
    if (!contract::hexKey(body["claim_hash"]) ||
        !call(pos::quotePath,result,&body,nullptr,job["key"]) ||
        topup::state(result.as<JsonVariantConst>(),JsonVariantConst())==topup::State::Invalid)
      return page("Retrying request","Check Wi-Fi and USB time");
    if (!next.set(ledger) || !next["request"]["quote"].set(result["quote"]) ||
        !next["request"]["expires"].set(result["expires"])) return block();
    if (result["status"]=="UNPAID") {
      if (!topup::validCode(result["request"],result["quote"]))
        return page("Unexpected QR","Payment paused");
      if (!next["request"]["code"].set(result["request"])) return block();
    }
    next["epoch"]=int64_t(time(nullptr));
    if (!save(next)) return;
    job=ledger["request"].as<JsonVariantConst>();
    secret=job["secret"];
  } else if (!call(String(pos::quotePath)+"/"+job["quote"].as<const char*>(),result,nullptr,secret)) {
    return page("Reconnecting","Wait. Do not pay again.");
  }
  switch (topup::state(result.as<JsonVariantConst>(),job)) {
    case topup::State::Waiting: {
      if (time(nullptr)>=job["expires"].as<int64_t>()) return page("Checking expiry","Please wait");
      if (visible) return;
      const char *code=job["code"];
      if (!topup::validCode(code,job["quote"])) return page("Check request","Do not pay again");
      posble::offer(job,code);
      esp_qrcode_config_t config={paint,16,ESP_QRCODE_ECC_LOW};
      rendered=false;
      if (esp_qrcode_generate(&config,code)!=ESP_OK || !rendered) return page("QR unavailable","Wait for expiry");
      visible=true;
      return;
    }
    case topup::State::Expired:
      if (!next.set(ledger)) return block();
      next.remove("request");
      if (save(next)) page("Request expired","No credit received",true);
      return;
    case topup::State::Detected:
      return page("In transit","Please wait");
    case topup::State::Paid: break;
    default: return page("Check request","Do not pay again");
  }
  page("Saving credit","Do not pay again");
  body.clear();
  body["quote"].set(job["quote"]);
  result.clear();
  if (!call(pos::claimPath,result,&body,secret) ||
      !pos::collect(ledger,result.as<JsonVariantConst>(),next,note)) return;
  next["epoch"]=int64_t(time(nullptr));
  if (save(next)) page("Payment received",pos::room(ledger)?"1 credit saved":"1 saved. Storage full.",true);
}
void command(JsonVariantConst cmd) {
  if (cmd["cmd"]=="hello") {
    Serial.println("SMARTTHING/3");
    Serial.println(panel::healthy()?panel::displayId():"DISPLAY ERROR");
  } else if (cmd["cmd"]=="status") {
    Serial.println(ready?"POS":"BLOCKED");
  } else if (cmd["cmd"]=="refill_status") {
    Serial.println(ready && !pos::busy(ledger)?"REFILL ready":"REFILL unavailable");
  } else if (cmd["cmd"]=="pos_probe" && ready && !pos::busy(ledger)) {
    JsonDocument info;
    bool ok=call("/v1/info",info);
    auto cap=info["clear_payment_requests"].as<JsonVariantConst>();
    ok=ok && cap["mode"]=="on" && cap["fee"]==0 && cap["quote"]==pos::quotePath &&
       cap["claim"]==pos::claimPath && cap["status"]=="/v1/payment/quote/{quote}";
    Serial.println(ok?"POS MINT READY":"POS MINT UNAVAILABLE");
  } else if (cmd["cmd"]=="pos_status" && ready) {
    Serial.printf("POS %u BUSY %d WIFI %d\n",unsigned(ledger["tokens"].size()),
                  pos::busy(ledger),WiFi.status()==WL_CONNECTED);
  } else if (cmd["cmd"]=="pos_network" && ready && cmd["epoch"].is<int64_t>() &&
             cmd["epoch"].as<int64_t>()>1767225600) {
    device::Store source;
    JsonDocument network;
    if (!source.savedNetwork(network)) { Serial.println("REJECT"); return; }
    network["pass"].set(network["password"]);
    network["cmd"]="pos_setup";
    network["epoch"].set(cmd["epoch"]);
    if (network.overflowed()) { Serial.println("REJECT"); return; }
    command(network.as<JsonVariantConst>());
  } else if (cmd["cmd"]=="pos_setup" && ready && cmd["epoch"].is<int64_t>() &&
             cmd["epoch"].as<int64_t>()>1767225600 && cmd["ssid"].is<const char*>() &&
             cmd["pass"].is<const char*>() && strlen(cmd["ssid"]) && strlen(cmd["ssid"])<=32 &&
             strlen(cmd["pass"])<=63) {
    JsonDocument next;
    if (!next.set(ledger) || !next["ssid"].set(cmd["ssid"]) || !next["pass"].set(cmd["pass"]) ||
        !next["epoch"].set(cmd["epoch"]) || !save(next)) { Serial.println("REJECT"); return; }
    Serial.println("POS SAVED");
    delay(300);
    ESP.restart();
  } else Serial.println("REJECT");
}
void usb() {
  static char line[768];
  static size_t used=0;
  while (Serial.available()) {
    char c=Serial.read();
    if (c=='\n') {
      JsonDocument cmd;
      if (used<sizeof(line) && !deserializeJson(cmd,line,used)) command(cmd.as<JsonVariantConst>());
      memset(line,0,sizeof(line));
      used=0;
    } else if (used<sizeof(line)) line[used++]=c;
  }
}
}

void setup() {
  Serial.begin(115200);
  delay(350);
  if (!panel::begin()) return;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (!vault.begin(ledger,"brazilpos")) return block();
  if (ledger["phase"]=="empty" && ledger["tokens"].isUnbound()) {
    ledger["phase"]="pos";
    ledger["tokens"].to<JsonArray>();
    if (!vault.save(ledger)) return block();
  }
  if (ledger["phase"]!="pos" || !pos::valid(ledger,note)) return block();
  ready=true;
  if (ledger["ssid"].is<const char*>()) online();
  if (pos::busy(ledger)) page("Checking payment","Do not pay again");
  else home();
}
void loop() {
  usb();
  if (ready) {
    if (pos::busy(ledger)) {
      if (visible) countdown();
      posble::tick();
      if (int32_t(millis()-nextPoll)>=0) {
        step();
        nextPoll=millis()+5000;
      }
    } else {
      auto input=panel::input();
      if (!input.wakeOnly && input.action==panel::Action::Primary &&
          ledger["ssid"].is<const char*>() && pos::room(ledger)) start();
    }
  }
  delay(20);
}
