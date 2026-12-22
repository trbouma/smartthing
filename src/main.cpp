#include <Arduino.h>
#include "gateway.h"
#include "panel.h"

using panel::draw;
enum class Stage { Empty, Ready, Review, Retry, Poll, Done, Blocked };
Stage stage = Stage::Empty;
String question, body, answer, ticket;
char token[2049]={};
bool early=false, displayReady=false;
uint32_t reviewTime=0;
int page=0;

void ready() {
  stage=Stage::Ready;
  draw(token[0] ? "1 credit loaded" : "Free check",question,"Check offer",
       token[0] ? "Review before spending" : "No token loaded");
}

bool plain(const char *s, size_t limit, bool empty=false) {
  if (!s || (!empty && !*s) || strlen(s)>limit) return false;
  for (;*s;++s) if (*s<32 || *s>126) return false;
  return true;
}

void load(char *data) {
  JsonDocument d;
  if (deserializeJson(d,data)) return;
  if (d["cmd"]=="hello") {
    Serial.println("SMARTTHING/1");
    Serial.println(displayReady ? (panel::touch==0x38?"DISPLAY V1":"DISPLAY V2") : "DISPLAY ERROR");
    return;
  }
  if (d["cmd"]!="load") return;
  const char *ssid=d["ssid"], *pass=d["password"], *q=d["question"], *t=d["token"];
  if (!displayReady || token[0] || stage==Stage::Poll || stage==Stage::Blocked ||
      !ssid || !*ssid || strlen(ssid)>32 || !pass || strlen(pass)>63 ||
      !plain(q,160) || strcasestr(q,"cashu") || !plain(t,2048,true) ||
      (*t && (strncmp(t,"cashuB",6) || strlen(t)<40 ||
       strspn(t,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_=")!=strlen(t)))) {
    Serial.println("REJECT");
    return;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid,pass);
  strlcpy(token,t,sizeof(token));
  question=q;
  answer="";
  ticket="";
  JsonDocument request;
  request["model"]=contract::model;
  request["messages"][0]["role"]="user";
  request["messages"][0]["content"]=question+" Answer briefly in plain ASCII, under 160 characters.";
  body="";
  serializeJson(request,body);
  Serial.println("LOADED");
  ready();
}

void usb() {
  static char buffer[3584];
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

void showAnswer() {
  stage=Stage::Done;
  memset(token,0,sizeof(token));
  ticket="";
  // Keep the complete answer in RAM. Pages of 126 chars fit even with word wrap.
  const int pages=(answer.length()+125)/126;
  draw("Answer",answer.substring(page*126,(page+1)*126),
       pages>1?"Next page":"Done",String("Paid 1 credit  ")+String(page+1)+"/"+String(pages));
}

void waitForReceipt() {
  stage=Stage::Poll;
  for (int i=0; i<4; ++i) {
    delay(1250);
    JsonDocument state;
    if (gateway::request("/api/settlement","",state,nullptr,ticket.c_str())!=200) break;
    if (state["settlement"]=="settled") return showAnswer();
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
  bool nowEarly=false;
  if (!gateway::connect() || !gateway::quote(body,nowEarly) || (retry && nowEarly!=early)) {
    stage=retry?Stage::Retry:Stage::Ready;
    return draw("Check failed","Check Wi-Fi, time and the Clear402 offer. No payment sent on this attempt.",
                retry?"Retry same request":"Check offer");
  }
  early=nowEarly;
  if (!paid) {
    if (!token[0]) return draw("Offer verified","Clear Brazil Inference Credits. Load one credit by USB for an answer.","Check again","No payment sent");
    stage=Stage::Review;
    reviewTime=millis();
    return draw("Mistral Small",question,"Pay 1 credit and ask","Clear Brazil / OpenRouter",true);
  }
  // Exact payments use Clear402's deterministic token-derived retry key.
  // Never create a new request or replace a token after an uncertain outcome.
  stage=Stage::Retry;
  draw("Asking Mistral","Keep power connected while Clear402 checks the payment.");
  JsonDocument result;
  int code=gateway::request(gateway::chat,body,result,token);
  if (code==409 || code==400) {
    stage=Stage::Blocked;
    return draw("Needs review","Token rejected or already bound. Check the original payment before using it again.");
  }
  auto outcome=contract::assess(result.as<JsonVariantConst>(),early);
  if (code!=200 || outcome==contract::Outcome::Invalid) {
    return draw("Unconfirmed","Keep the same token and question. Tap to resume this purchase.","Retry same request");
  }
  answer=result["choices"][0]["message"]["content"].as<String>();
  for (size_t i=0; i<answer.length(); ++i)
    if (answer[i]<32 || answer[i]>126) answer.setCharAt(i,' ');
  page=0;
  if (outcome==contract::Outcome::Settled) return showAnswer();
  ticket=result["ticket"].as<String>();
  draw("Confirming","Checking the payment receipt.");
  waitForReceipt();
}

void welcome() {
  stage=Stage::Empty;
  draw("Ask an LLM","Load a question from your Mac over USB. Check the price for free before using an Inference Credit.",
       "How to load",panel::touch==0x38?"V1 / Ready for USB":"V2 / Ready for USB");
}

void setup() {
  Serial.begin(115200);
  delay(350);
  displayReady=panel::begin();
  if (displayReady) welcome();
}

void loop() {
  usb();
  if (!displayReady) { delay(50); return; }
  if (stage==Stage::Review && millis()-reviewTime>45000) ready();
  const int y=panel::press();
  if (y>=368 && y<=428) {
    switch (stage) {
      case Stage::Empty: {
        static bool guide=false;
        guide=!guide;
        if (guide) draw("USB setup","Run tools/load.py on your Mac. Enter 2.4 GHz Wi-Fi details and a question. Use --fund for one Inference Credit.","Back","RAM only / USB");
        else welcome();
        break;
      }
      case Stage::Ready: check(false); break;
      case Stage::Review: if (millis()-reviewTime>=1000) check(true); break;
      case Stage::Retry: check(true); break;
      case Stage::Poll: waitForReceipt(); break;
      case Stage::Done:
        if (answer.length()>126) {
          page=(page+1)%((answer.length()+125)/126);
          showAnswer();
        } else {
          answer="";
          welcome();
        }
        break;
      default: break;
    }
  }
  delay(20);
}
