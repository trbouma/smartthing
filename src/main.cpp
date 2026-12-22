#include <Arduino.h>
#include "gateway.h"
#include "panel.h"

using panel::draw;
enum class Stage { Empty, Guide, Ready, Review, Retry, Poll, Done, Blocked };
Stage stage=Stage::Empty;
String question, body, answer, ticket, key, offer, change;
char token[8193]={};
int balance=0, page=0;
bool early=false, displayReady=false;
uint32_t reviewTime=0;

String funds() {
  return String(balance)+(balance==1?" credit left":" credits left");
}

void welcome() {
  stage=Stage::Empty;
  draw("Infinite Why","Start a chain of questions. Each tap asks why the previous answer is true. Connect your Mac to load credits.",
       "How to load",panel::touch==0x38?"V1 / Ready for USB":"V2 / Ready for USB");
}

bool plain(const char *s, size_t limit, bool empty=false) {
  if (!s || (!empty && !*s) || strlen(s)>limit) return false;
  for (;*s;++s) if (*s<32 || *s>126) return false;
  return true;
}

void makeBody() {
  JsonDocument request;
  request["model"]=contract::model;
  request["messages"][0]["role"]="user";
  request["messages"][0]["content"]=question+" Answer briefly in plain ASCII, under 160 characters.";
  body="";
  serializeJson(request,body);
}

void load(char *data) {
  JsonDocument d;
  if (deserializeJson(d,data)) return;
  if (d["cmd"]=="hello") {
    Serial.println("SMARTTHING/2");
    Serial.println(displayReady ? (panel::touch==0x38?"DISPLAY V1":"DISPLAY V2") : "DISPLAY ERROR");
    return;
  }
  if (d["cmd"]!="load") return;
  const char *ssid=d["ssid"], *pass=d["password"], *q=d["question"], *t=d["token"];
  int amount=d["amount"] | -1;
  bool pending=d["pending"] | false;
  const char *saved=d["quote"] | "";
  if (!displayReady || balance || stage==Stage::Blocked ||
      !ssid || !*ssid || strlen(ssid)>32 || !pass || strlen(pass)>63 ||
      !plain(q,380) || strcasestr(q,"cashuB") || strcasestr(q,"cashuA") || !plain(t,8192,true) ||
      amount<0 || amount>100 || (amount>0)!=bool(*t) ||
      (pending && (!amount || (amount>1 && !contract::hexKey(saved)))) ||
      (*t && (!contract::hexKey(d["key"]) || strncmp(t,"cashuB",6) || strlen(t)<40 ||
       strspn(t,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_=")!=strlen(t)))) {
    Serial.println("REJECT");
    return;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid,pass);
  strlcpy(token,t,sizeof(token));
  question=q;
  balance=amount;
  key=d["key"] | "";
  offer=pending && amount>1?saved:"";
  answer=change=ticket="";
  makeBody();
  Serial.println("LOADED");
  stage=pending?Stage::Retry:Stage::Ready;
  draw(pending?"Recover":"Infinite Why",question.substring(0,160),
       pending?"Resume purchase":"Check offer",balance?funds():"No token loaded");
}

void usb() {
  static char buffer[12288];
  static size_t used=0;
  static bool overflow=false;
  while (Serial.available()) {
    int c=Serial.read();
    if (c<0) break;
    if (c=='\n') {
      buffer[used]=0;
      if (!overflow) load(buffer);
      memset(buffer,0,sizeof(buffer));
      used=0;
      overflow=false;
    } else if (used<sizeof(buffer)-1) buffer[used++]=char(c);
    else overflow=true;
  }
}

// Only the attached loader with the saved purchase key may authorize a
// submission or receive change. No unsolicited tokens on a serial console.
bool exchange(JsonDocument &event, const char *expected, JsonDocument &reply) {
  String packet;
  serializeJson(event,packet);
  if (event.overflowed() || packet.length()!=measureJson(event)) return false;
  Serial.println(packet);
  uint32_t start=millis();
  String line;
  while (millis()-start<8000 && line.length()<2048) {
    int c=Serial.read();
    if (c<0) { delay(5); continue; }
    if (c=='\n') {
      reply.clear();
      return !deserializeJson(reply,line) && reply["cmd"]==expected;
    }
    line+=char(c);
  }
  return false;
}

bool authorized(const char *event, const char *cmd) {
  JsonDocument request, reply;
  request["event"]=event;
  request["quote"]=offer;
  return exchange(request,cmd,reply) && reply["key"]==key;
}

void pauseSession() {
  stage=Stage::Blocked;
  draw("Session paused","Restart this board and run tools/load.py --resume with the same journal. Never load a second token.");
}

void showAnswer() {
  stage=Stage::Done;
  bool more=(page+1)*126<answer.length();
  draw("Answer",answer.substring(page*126,(page+1)*126),
       more?"Next page":balance?"Why?  -  1 credit":"Done",funds(),!more && balance);
  reviewTime=millis();
}

void settle() {
  if (!authorized("save","accept")) return pauseSession();
  JsonDocument result, reply;
  result["event"]="result";
  result["key"]=key;
  result["token"]=change;
  result["answer"]=answer.substring(0,320);
  if (!exchange(result,"saved",reply) || !contract::hexKey(reply["key"]) ||
      !plain(reply["question"],380)) return pauseSession();
  // The Mac has durably saved the next turn and validated its Cashu proofs.
  balance--;
  memset(token,0,sizeof(token));
  strlcpy(token,change.c_str(),sizeof(token));
  key=reply["key"].as<String>();
  question=reply["question"].as<String>();
  ticket=offer=change="";
  makeBody();
  page=0;
  showAnswer();
}

void waitForReceipt() {
  stage=Stage::Poll;
  for (int i=0; i<4; ++i) {
    delay(1250);
    JsonDocument state;
    if (gateway::request("/api/settlement","",state,nullptr,ticket.c_str())!=200) break;
    if (state["settlement"]=="settled") return settle();
    if (state["settlement"]!="pending") {
      stage=Stage::Blocked;
      return draw("Needs review","Check the purchase with Clear402 before using this token again.");
    }
  }
  draw("Pending","Waiting for the gateway receipt. Check again without paying twice.","Check receipt");
}

void check(bool paid) {
  bool retry=stage==Stage::Retry;
  draw("Connecting","Checking Wi-Fi, clock and the one-credit Clear402 offer.");
  String current;
  if (!gateway::connect() || !gateway::quote(body,early,balance,current) ||
      ((retry || stage==Stage::Review) && current!=offer)) {
    stage=retry?Stage::Retry:Stage::Ready;
    return draw("Check failed","Check Wi-Fi, time and the Clear402 offer. No payment sent on this attempt.",
                retry?"Retry same request":"Check offer");
  }
  offer=current;
  if (!paid) {
    if (!balance) return draw("Offer verified","Clear Brazil Inference Credits. Load up to 100 credits by USB.","Check again","No payment sent");
    stage=Stage::Review;
    reviewTime=millis();
    return draw("Mistral Small",question.substring(0,160),"Answer  -  1 credit",funds(),true);
  }
  if (!balance || !authorized("prepare","proceed")) return pauseSession();
  stage=Stage::Retry;
  draw("Asking Mistral","Keep the Mac connected while Clear402 checks the payment.");
  JsonDocument result;
  int code=gateway::request(gateway::chat,body,result,token,nullptr,key.c_str(),offer.c_str());
  if (code==409 || code==400) {
    stage=Stage::Blocked;
    return draw("Needs review","Token rejected or already bound. Check the original payment before using it again.");
  }
  auto outcome=contract::assess(result.as<JsonVariantConst>(),early,balance,token);
  if (code!=200 || outcome==contract::Outcome::Invalid) {
    return draw("Unconfirmed","Keep the same token and question. Tap to resume this purchase.","Retry same request");
  }
  answer=result["choices"][0]["message"]["content"].as<String>();
  for (size_t i=0; i<answer.length(); ++i)
    if (answer[i]<32 || answer[i]>126) answer.setCharAt(i,' ');
  if (balance>1) change=result["payment"]["change_token"].as<String>();
  if (outcome==contract::Outcome::Settled) return settle();
  ticket=result["ticket"].as<String>();
  draw("Confirming","Checking the payment receipt.");
  waitForReceipt();
}

void setup() {
  Serial.setRxBufferSize(12288);
  Serial.begin(115200);
  delay(350);
  displayReady=panel::begin();
  if (displayReady) welcome();
}

void loop() {
  usb();
  if (!displayReady) { delay(50); return; }
  if (stage==Stage::Review && millis()-reviewTime>45000) {
    stage=Stage::Ready;
    draw("Infinite Why",question.substring(0,160),"Check offer",funds());
  }
  int y=panel::press();
  if (y>=368 && y<=428) {
    switch (stage) {
      case Stage::Empty:
        stage=Stage::Guide;
        draw("USB setup","Run tools/load.py on your Mac. Use --fund for up to 100 credits. Keep the loader open.","Back","Encrypted Mac journal");
        break;
      case Stage::Guide: welcome(); break;
      case Stage::Ready: check(false); break;
      case Stage::Review: if (millis()-reviewTime>=1000) check(true); break;
      case Stage::Retry: check(true); break;
      case Stage::Poll: waitForReceipt(); break;
      case Stage::Done:
        if ((page+1)*126<answer.length()) { ++page; showAnswer(); }
        else if (!balance) { answer=""; welcome(); }
        else if (millis()-reviewTime>=1000) check(true);
        break;
      default: break;
    }
  }
  delay(20);
}
