#include <Arduino.h>
#include "gateway.h"
#include "panel.h"
#include "device_store.h"
#include "modes.h"

using panel::draw;
enum class Stage { Empty, Guide, Ready, Review, Retry, Poll, Done, Blocked };
Stage stage=Stage::Empty;
String question, body, answer, ticket, key, offer, change;
char token[8193]={};
int balance=0, page=0;
bool early=false, displayReady=false;
uint32_t reviewTime=0;
device::Store store;
JsonDocument session;
bool standalone=false,storageReady=false;
bool haiku=false, poemFits=false;
const char *modeTitle() { return haiku?"Infinite Haiku":"Infinite Why"; }
const char *modeName() { return haiku?"haiku":"why"; }
void showAnswer();
void pauseSession();

String funds() {
  return String(balance)+(balance==1?" credit left":" credits left");
}

void welcome() {
  stage=Stage::Empty;
  draw("SmartThing","Choose Infinite Why or Infinite Haiku on your Mac. Each paid tap costs one Inference Credit.",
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
  request["messages"][0]["content"]=String(modes::prompt(haiku,question.c_str()).c_str());
  body="";
  serializeJson(request,body);
}

void connectWifi(const char *ssid, const char *pass) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid,pass);
}

bool restore() {
  if (!contract::hexKey(session["slot"])) return false;
  if (session["phase"]=="empty") { welcome(); return true; }
  const char *ssid=session["ssid"], *pass=session["password"], *t=session["token"];
  const char *q=session["question"];
  balance=session["amount"] | -1;
  if (!ssid || !pass || !t || !plain(q,380) || balance<0 || balance>100 ||
      (balance && (!device::validToken(t,balance) || !contract::hexKey(session["key"]))) ||
      (!balance && *t)) return false;
  if (!session["mode"].isUnbound() && session["mode"]!="why" && session["mode"]!="haiku") return false;
  haiku=session["mode"]=="haiku";
  standalone=true;
  connectWifi(ssid,pass);
  question=q;
  key=session["key"] | "";
  ticket=session["ticket"] | "";
  offer=session["quote"] | "";
  answer=session["answer"] | "";
  strlcpy(token,t,sizeof(token));
  change="";
  page=0;
  makeBody();
  if (session["phase"]=="poll" && balance==1 && contract::hexKey(ticket.c_str()) && answer.length()) {
    stage=Stage::Poll;
    draw("Pending","Check the existing payment receipt.","Check receipt");
  } else if (session["phase"]=="pending" && balance) {
    if (session["body"].as<String>()!=body || (balance>1 && !contract::hexKey(offer.c_str()))) return false;
    stage=Stage::Retry;
    draw("Recover",question.substring(0,160),"Resume purchase",funds());
  } else if (session["phase"]=="answer" && answer.length()) showAnswer();
  else if (session["phase"]=="ready") {
    stage=Stage::Ready;
    draw(modeTitle(),question.substring(0,160),"Check offer",balance?funds():"Wi-Fi saved / Free check");
  } else return false;
  return true;
}

bool checkpoint(const char *phase) {
  session["phase"]=phase;
  session["mode"]=modeName();
  session["question"]=question;
  session["amount"]=balance;
  session["token"]=String(token);
  session["key"]=key;
  session["quote"]=offer;
  session["body"]=body;
  session["ticket"]=ticket;
  session["answer"]=answer;
  if (!contract::hexKey(session["slot"]) || session["token"].as<String>()!=token || session["body"].as<String>()!=body || session["question"].as<String>()!=question ||
      session["answer"].as<String>()!=answer || session["key"].as<String>()!=key) return false;
  return store.save(session);
}

void rejectStorage() {
  storageReady=false;
  stage=Stage::Blocked;
  draw("Storage error","Session paused. Restart to read the saved state. Do not erase flash or load a replacement token.");
}

void load(char *data) {
  JsonDocument d;
  if (deserializeJson(d,data)) return;
  if (d["cmd"]=="hello") {
    Serial.println("SMARTTHING/3");
    Serial.println(displayReady ? (panel::touch==0x38?"DISPLAY V1":"DISPLAY V2") : "DISPLAY ERROR");
    return;
  }
  if (d["cmd"]=="mode") {
    Serial.println(haiku?"MODE haiku":"MODE why");
    return;
  }
  if (d["cmd"]=="modes") {
    Serial.println("MODES why haiku");
    return;
  }
  if (d["cmd"]=="switch") {
    // Never mutate an in-flight body, ticket, quote or recovery key.
    const char *seed=d["question"];
    if (!standalone || !displayReady || !storageReady ||
        (stage!=Stage::Ready && stage!=Stage::Done) ||
        (session["phase"]!="ready" && session["phase"]!="answer") ||
        (d["mode"]!="why" && d["mode"]!="haiku") ||
        !plain(seed,160) || strcasestr(seed,"cashu") || !*seed) {
      Serial.println("REJECT"); return;
    }
    haiku=d["mode"]=="haiku";
    question=seed;
    answer=change=ticket=offer="";
    page=0;
    makeBody();
    if (!checkpoint("ready")) { Serial.println("REJECT"); return rejectStorage(); }
    stage=Stage::Ready;
    Serial.println("LOADED");
    draw(modeTitle(),question,"Check offer",funds());
    return;
  }
  if (d["cmd"]=="status") {
    if (!storageReady || stage==Stage::Blocked) Serial.println("BLOCKED");
    else if (!standalone) Serial.println(balance?"USB":"EMPTY");
    else Serial.println(balance?"FUNDED":"UNFUNDED");
    return;
  }
  if (d["cmd"]=="forget") {
    if (!storageReady || balance || stage==Stage::Blocked || !standalone) {
      Serial.println("REJECT"); return;
    }
    session.clear();
    session["version"]=1;
    session["phase"]="empty";
    session["slot"]=device::randomId();
    if (!store.save(session)) { Serial.println("REJECT"); return rejectStorage(); }
    WiFi.disconnect(true);
    standalone=false;
    welcome();
    Serial.println("LOADED");
    return;
  }
  if (d["cmd"]=="slot") {
    if (!storageReady || !displayReady || stage==Stage::Blocked) Serial.println("REJECT");
    else {
      Serial.print(balance?"BUSY ":"SLOT ");
      Serial.println(session["slot"].as<const char*>());
    }
    return;
  }
  if (d["cmd"]=="wifi") {
    const char *ssid=d["ssid"], *pass=d["password"];
    if (!storageReady || !standalone || !ssid || !*ssid || strlen(ssid)>32 || !pass || strlen(pass)>63) {
      Serial.println("REJECT"); return;
    }
    session["ssid"]=String(ssid);
    session["password"]=String(pass);
    if (!store.save(session)) { Serial.println("REJECT"); return rejectStorage(); }
    connectWifi(ssid,pass);
    Serial.println("LOADED");
    return;
  }
  if (d["cmd"]!="load") return;
  const char *ssid=d["ssid"], *pass=d["password"], *q=d["question"], *t=d["token"];
  int amount=d["amount"] | -1;
  bool pending=d["pending"] | false;
  const char *saved=d["quote"] | "";
  bool local=d["standalone"] | false;
  if (!displayReady || !storageReady || balance || stage==Stage::Blocked ||
      (!d["mode"].isUnbound() && d["mode"]!="why" && d["mode"]!="haiku") ||
      (local && (d["slot"].as<String>()!=session["slot"].as<String>() || (amount>0 && !device::validToken(t,amount)))) ||
      !ssid || !*ssid || strlen(ssid)>32 || !pass || strlen(pass)>63 ||
      !plain(q,380) || strcasestr(q,"cashuB") || strcasestr(q,"cashuA") || !plain(t,8192,true) ||
      amount<0 || amount>100 || (amount>0)!=bool(*t) ||
      (pending && (!amount || (amount>1 && !contract::hexKey(saved)))) ||
      (*t && (!contract::hexKey(d["key"]) || strncmp(t,"cashuB",6) || strlen(t)<40 ||
       strspn(t,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_=")!=strlen(t)))) {
    Serial.println("REJECT");
    return;
  }
  haiku=d["mode"]=="haiku";
  standalone=local;
  strlcpy(token,t,sizeof(token));
  question=q;
  balance=amount;
  key=d["key"] | "";
  offer=pending && amount>1?saved:"";
  answer=change=ticket="";
  makeBody();
  if (standalone) {
    session["ssid"]=String(ssid);
    session["password"]=String(pass);
    session["slot"]=device::randomId();
    if (d["answer"].is<const char*>() && !pending && amount) {
      String previous=d["answer"].as<String>();
      String flat=previous;
      if (haiku) flat.replace('\n',' ');
      if (plain(flat.c_str(),320)) answer=previous;
    }
    if (!checkpoint(pending?"pending":answer.length()?"answer":"ready")) {
      Serial.println("REJECT"); return rejectStorage();
    }
  }
  connectWifi(ssid,pass);
  Serial.println("LOADED");
  if (standalone && answer.length()) { page=0; return showAnswer(); }
  stage=pending?Stage::Retry:Stage::Ready;
  draw(pending?"Recover":modeTitle(),question.substring(0,160),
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
  std::string lines[3];
  poemFits=haiku && modes::verses(answer.c_str(),lines);
  bool more=!poemFits && (page+1)*126<answer.length();
  String excerpt=answer.substring(page*126,(page+1)*126);
  if (haiku) excerpt.replace('\n',' ');
  const char *next=haiku?"Next haiku  -  1 credit":"Why?  -  1 credit";
  draw(haiku?"Infinite Haiku":"Answer",excerpt,
       more?"Next page":balance?next:"Done",funds(),!more && balance,
       poemFits?lines:nullptr,true);
  reviewTime=millis();
}

void settleLocal() {
  // Keep the last durable pending request until the replacement is verified.
  if (balance<1 || (balance>1 && !device::validToken(change.c_str(),balance-1)) ||
      (balance==1 && change.length())) return rejectStorage();
  answer.trim();
  if (!answer.length() || strcasestr(answer.c_str(),"cashuB") || strcasestr(answer.c_str(),"cashuA")) {
    return rejectStorage();
  }
  if (haiku) question=modes::nextPoem(answer.c_str()).c_str();
  else question="Why is this so? Explain the underlying cause of: " + answer.substring(0,320);
  --balance;
  memset(token,0,sizeof(token));
  strlcpy(token,change.c_str(),sizeof(token));
  key=device::randomId();
  ticket=offer=change="";
  makeBody();
  if (!checkpoint("answer")) return rejectStorage();
  page=0;
  showAnswer();
}

void settle() {
  if (standalone) return settleLocal();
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
  if (!gateway::connect()) return draw("Offline","Connect to Wi-Fi and try again.","Check receipt");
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
    return draw(haiku?"Infinite Haiku":"Mistral Small",question.substring(0,160),haiku?"Write haiku  -  1 credit":"Answer  -  1 credit",funds(),true);
  }
  if (!balance) return;
  if (standalone) {
    if (!retry && !checkpoint("pending")) return rejectStorage();
  } else if (!authorized("prepare","proceed")) return pauseSession();
  stage=Stage::Retry;
  draw("Asking Mistral","Waiting for Clear402 to confirm payment.");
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
    if ((answer[i]<32 || answer[i]>126) && !(haiku && answer[i]=='\n')) answer.setCharAt(i,' ');
  if (balance>1) change=result["payment"]["change_token"].as<String>();
  if (outcome==contract::Outcome::Settled) return settle();
  ticket=result["ticket"].as<String>();
  if (standalone && !checkpoint("poll")) return rejectStorage();
  draw("Confirming","Checking the payment receipt.");
  waitForReceipt();
}

void setup() {
  Serial.setRxBufferSize(12288);
  Serial.begin(115200);
  delay(350);
  displayReady=panel::begin();
  if (!displayReady) return;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA); // Enable the ESP32 hardware random source before key generation.
  storageReady=store.begin(session);
  if (!storageReady || !restore()) rejectStorage();
}

void loop() {
  usb();
  if (!displayReady) { delay(50); return; }
  if (stage==Stage::Review && millis()-reviewTime>45000) {
    stage=Stage::Ready;
    draw(modeTitle(),question.substring(0,160),"Check offer",funds());
  }
  int y=panel::press();
  if (panel::idle(y)) { delay(20); return; }
  if (y>=368 && y<=428) {
    switch (stage) {
      case Stage::Empty:
        stage=Stage::Guide;
        draw("USB setup","Run tools/load.py on your Mac. Use --standalone --fund for battery mode.","Back","Clear402 / Wi-Fi");
        break;
      case Stage::Guide: welcome(); break;
      case Stage::Ready: check(false); break;
      case Stage::Review: if (millis()-reviewTime>=1000) check(true); break;
      case Stage::Retry: check(true); break;
      case Stage::Poll: waitForReceipt(); break;
      case Stage::Done:
        if (!poemFits && (page+1)*126<answer.length()) { ++page; showAnswer(); }
        else if (!balance) {
          if (standalone) {
            String slot=session["slot"].as<String>();
            session.clear();
            session["version"]=1;
            session["phase"]="empty";
            session["slot"]=slot;
            if (!store.save(session)) return rejectStorage();
            standalone=false;
          }
          answer=""; welcome();
        }
        else if (millis()-reviewTime>=1000) check(true);
        break;
      default: break;
    }
  }
  delay(20);
}
