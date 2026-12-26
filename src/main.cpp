#include <Arduino.h>
#include "gateway.h"
#include "brief_mix.h"
#include "block_feed.h"
#include "panel.h"
#include "device_store.h"
#include "mint_state.h"
#include "modes.h"
#include "nearby.h"
#ifdef SMARTTHING_CROWPANEL
#include "float_transfer.h"
#include "qr_funding.h"
#endif
#include "reserves.h"
#include <esp_sntp.h>
#include <atomic>

using panel::draw;
using panel::Action;
enum class Stage { Empty, Guide, Ready, Review, Retry, Poll, Done, Blocked };
Stage stage=Stage::Empty;
String question, body, answer, ticket, key, offer, change;
char token[8193]={};
int balance=0, page=0;
unsigned batchMask=0;
int tenderAmount=0;
bool early=false, displayReady=false;
uint32_t reviewTime=0;
device::Store store;
JsonDocument session;
bool standalone=false,storageReady=false;
bool haiku=false, trivia=false, hourly=false, poemFits=false;
modes::TriviaSchedule triviaSchedule;
bool chatter=false;
modes::Conversation chat;
#ifdef SMARTTHING_CROWPANEL
constexpr bool supportsBrief=true;
#else
constexpr bool supportsBrief=false;
#endif
bool monitor=false;
blockmonitor::Block latest;
blockmonitor::Schedule blockSchedule;
uint32_t monitorStart=0;
String blockStatus;
#ifdef SMARTTHING_CROWPANEL
static char blockQuote[24]={};
#endif
bool mixBlockChecked=false;
bool dailyMix=false;
bool world=false,clockShown=false,tenMinuteBrief=false;
String edition,cutoff,zone;
int queuedBrief=0;
std::atomic<time_t> syncedAt{0};
bool clockReady() {
  time_t now=time(nullptr),sync=syncedAt.load();
  return sync>=1767225600 && now>=sync && now-sync<86400;
}
tm localClock() {
  time_t now=time(nullptr);
  tm local{};
  localtime_r(&now,&local);
  return local;
}
unsigned mixStep() { return (session["mixStep"] | 0u)%mix::cycle; }
String nextBrief() {
  if (!clockReady()) return "Waiting for network time";
  if (tenMinuteBrief) return String(brief::intervalNext(time(nullptr)).c_str())+(zone=="UTC"?" UTC":" Toronto")+" / "+mix::title(mix::kind(mix::advance(mixStep())));
  return String(brief::next(localClock()))+" "+(zone=="UTC"?"UTC":"Toronto");
}
bool validMode(JsonVariantConst d) {
  return (d["mode"]=="chatterbox") || d["mode"]=="blockmonitor" || d["mode"]=="why" || d["mode"]=="haiku" || d["mode"]=="trivia" ||
    (supportsBrief && d["mode"]=="brief" && brief::supported(d["timezone"]) &&
     (d["dailyMix"].isUnbound() || (d["dailyMix"].is<bool>() &&
       (!d["dailyMix"].as<bool>() || d["briefTen"]==true))) &&
     (d["briefTen"].isUnbound() || d["briefTen"].is<bool>()));
}
void selectMode(JsonVariantConst config) {
  mixBlockChecked=false;
  monitor=config["mode"]=="blockmonitor";
  if (monitor) {
    latest={};
#ifdef SMARTTHING_CROWPANEL
    blockQuote[0]=0;
#endif
    blockSchedule={};
    monitorStart=millis();
    blockStatus="Connecting...";
    configTime(0,0,"time.cloudflare.com","pool.ntp.org");
  }
  world=supportsBrief && config["mode"]=="brief";
  tenMinuteBrief=world && config["briefTen"]==true;
  dailyMix=tenMinuteBrief && config["dailyMix"]==true;
  edition=cutoff="";
  queuedBrief=0;
  if (world) {
    zone=config["timezone"].as<String>();
    syncedAt.store(0);
    sntp_set_time_sync_notification_cb([](struct timeval *tv){ syncedAt.store(tv->tv_sec); });
    configTzTime(zone=="UTC"?"UTC0":brief::eastern,"time.cloudflare.com","pool.ntp.org");
  }
  chatter=config["mode"]=="chatterbox";
  chat={};
  if (chatter) {
    chat.topic=config["question"].as<const char*>();
  }
  haiku=config["mode"]=="haiku";
  trivia=config["mode"]=="trivia";
  hourly=trivia && config["hourly"]==true;
  triviaSchedule.start(millis());
}

const char *modeTitle() { return chatter?"Chatterbox":monitor?"Block Monitor":world?"World Brief":trivia?"Random Trivia":haiku?"Infinite Haiku":"Infinite Why"; }
const char *modeName() { return chatter?"chatterbox":monitor?"blockmonitor":world?"brief":trivia?"trivia":haiku?"haiku":"why"; }
void showAnswer();
void showChat(const String &notice="");
void pauseSession();

int reserve() { return standalone ? reserves::total(session) : 0; }
bool &showingFunds=panel::backLink;
uint32_t fundsTime=0;
bool room() { return !balance || reserves::fits(session,1); }
bool uniqueRefill(const char *candidate,int amount) {
  std::set<std::string> held;
  if (balance && !device::validToken(token,balance,&held)) return false;
  for (auto item:reserves::list(session))
    if (!device::validToken(item["token"],item["amount"],&held)) return false;
#ifdef SMARTTHING_CROWPANEL
  if (giveaway::available(session) && !device::validToken(session["float"]["note"],1,&held)) return false;
#endif
  return device::validToken(candidate,amount,&held);
}
bool canRefill() {
#ifdef SMARTTHING_CROWPANEL
  if (giveaway::pending(session) || !session["qrFunding"].isUnbound()) return false;
#endif
  return refill::available(standalone,stage==Stage::Ready || stage==Stage::Done);
}

uint32_t nextTurnSeconds() {
  if (!standalone || !storageReady || balance<=0 ||
      (stage!=Stage::Ready && stage!=Stage::Done)) return 0;
#ifdef SMARTTHING_CROWPANEL
  if (giveaway::pending(session)) return 0;
#endif
  if (chatter && !chat.paused) return chat.timer.secondsLeft(millis());
  return trivia && hourly?triviaSchedule.secondsLeft(millis()):0;
}

String funds() {
  panel::countdownSeconds=nextTurnSeconds();
  panel::refillLink=canRefill();
  panel::breakdown="Active "+String(balance)+"  Reserve "+String(reserve());
  return String(balance+reserve())+(balance+reserve()==1?" credit left":" credits left")+(chatter && balance?(chat.paused?" / paused":" / 1 per 10m"):hourly && balance?" / 1 per hr":"");
}

String utcStamp(time_t stamp,const char *format) {
  tm utc{};
  char buf[32]={};
  if (gmtime_r(&stamp,&utc)) strftime(buf,sizeof(buf),format,&utc);
  return String(buf);
}

void showBlock() {
  panel::countdownSeconds=0;
  panel::breakdown="";
  panel::refillLink=canRefill();
  String mined=utcStamp(latest.timestamp,"%Y-%m-%d %H:%M UTC");
#ifdef SMARTTHING_CROWPANEL
  panel::blockScreen(latest,mined,blockStatus,blockQuote);
#else
  panel::blockScreen(latest,mined,blockStatus);
#endif
}

void updateBlock() {
  const uint32_t now=millis();
  if (!blockSchedule.due(now)) return;
  bool online=WiFi.status()==WL_CONNECTED && time(nullptr)>=1767225600;
  if (!online && !blockSchedule.started && now-monitorStart<30000) return;
  blockSchedule.mark(now);
  bool fresh=online && blockmonitor::fetch(latest);
#ifdef SMARTTHING_CROWPANEL
  if (online) blockmonitor::fetchUsd(blockQuote);
  else blockQuote[0]=0;
#endif
  if (fresh) {
    blockStatus=utcStamp(time(nullptr),"Checked %H:%M UTC");
  } else {
    blockStatus=latest.height?"Stale / retry in 10 min":"Offline / retry in 10 min";
    if (WiFi.status()!=WL_CONNECTED) WiFi.reconnect();
  }
  showBlock();
}

#ifdef SMARTTHING_CROWPANEL
bool showMixBlock(const String &notice) {
  bool fresh=false;
  // Redrawing after a menu visit must not trigger another HTTPS request.
  if (!mixBlockChecked && clockShown && WiFi.status()==WL_CONNECTED) {
    mixBlockChecked=true;
    fresh=blockmonitor::fetch(latest);
    blockmonitor::fetchUsd(blockQuote);
    blockStatus=fresh?utcStamp(time(nullptr),"Checked %H:%M UTC"):
                String(latest.height?"Stale / update failed":"Update failed");
  }
  panel::mixBlock(latest,utcStamp(latest.timestamp,"%Y-%m-%d %H:%M UTC"),
                  mixBlockChecked?blockStatus:String(latest.height?"Stale / offline":"Waiting for network"),
                  mixBlockChecked?blockQuote:"",nextBrief(),funds(),notice,balance>0);
  reviewTime=millis();
  return fresh && panel::healthy();
}
#endif

void showBrief(const String &notice="") {
#ifdef SMARTTHING_CROWPANEL
  stage=answer.length()?Stage::Done:Stage::Ready;
  clockShown=clockReady();
  if (tenMinuteBrief && mix::kind(mixStep())!=mix::News && !session["showNews"].as<bool>())
  {
    auto step=mixStep();
    if (mix::kind(step)==mix::Block) {
      showMixBlock(notice);
      return;
    }
    auto card=mix::card(step,session["mixSeed"] | 0u);
    daily::Card purchased;
    if (dailyMix && session["cardSlot"].is<bool>()) {
      unsigned cursor=session["cardCursor"] | 0u;
      int i=daily::index(cursor,mix::kind(step));
      if (i<0) {
        // Only advance through the built-in deck on its own rounds.
        card=mix::card((cursor/10)*5+step%5,session["mixSeed"] | 0u);
      } else {
        JsonDocument cache;
        if (store.readCards(session["cardSlot"].as<bool>(),cache) &&
            purchased.parse(cache[i].as<std::string>(),mix::kind(step)==mix::Poetry))
          card={purchased.first.c_str(),purchased.second.c_str(),purchased.by.c_str()};
      }
    }
    panel::localCard(step,card,nextBrief(),funds(),notice,balance>0);
  }
  else panel::worldBrief(answer,nextBrief(),funds(),notice,balance>0,tenMinuteBrief);
  reviewTime=millis();
#endif
}

void welcome() {
  monitor=false;
  world=chatter=false;
  panel::refillLink=false;
  panel::standaloneHeader=false;
  stage=Stage::Empty;
  draw("SmartThing",supportsBrief?"Choose World Brief, Why, Haiku or Trivia on your Mac. Each costs one Inference Credit.":"Choose Why, Haiku, Trivia or Chatterbox on your Mac. Each purchase costs one Inference Credit.",
       "How to load",panel::readyNote());
}

bool plain(const char *s, size_t limit, bool empty=false) {
  if (!s || (!empty && !*s) || strlen(s)>limit) return false;
  for (;*s;++s) if (*s<32 || *s>126) return false;
  return true;
}

void makeBody() {
  if (monitor) { body=""; return; }
  if (world) {
    body=brief::body(edition.c_str()).c_str();
    return;
  }
  JsonDocument request;
  request["model"]=contract::model;
  request["messages"][0]["role"]="user";
  auto prompt=chatter?chat.prompt(question.c_str()):
              trivia?modes::triviaPrompt(question.c_str()):modes::prompt(haiku,question.c_str());
  request["messages"][0]["content"]=String(prompt.c_str());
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
  std::set<std::string> held;
  if (!ssid || !pass || !t || !plain(q,380) || balance<0 || balance>credit::maxTender ||
      (balance && (!device::validToken(t,balance,&held) || !contract::hexKey(session["key"]))) ||
      (!balance && *t)) return false;
  if (!session["mode"].isUnbound() && !validMode(session.as<JsonVariantConst>())) return false;
  if (session["mode"]=="blockmonitor" && session["phase"]!="ready") return false;
  selectMode(session.as<JsonVariantConst>());
  if (chatter) {
    const char *topic=session["chatTopic"];
    if (!plain(topic,160) || !session["chatPaused"].is<bool>() ||
        !session["chatTurn"].is<int>()) return false;
    chat.topic=topic;
    chat.paused=session["chatPaused"].as<bool>();
    chat.turn=session["chatTurn"].as<int>();
    if (chat.turn<0 || chat.turn>2 || (!chat.turn && chat.topic!=q)) return false;
  }
  if (world) {
    if (session["phase"]=="poll" || !session["briefSlot"].is<int>() ||
        (tenMinuteBrief && (!session["briefTick"].is<int>() || session["briefTick"].as<int>()<0))) return false;
    if (session["phase"]=="pending") {
      edition=session["edition"].as<String>();
      cutoff=session["cutoff"].as<String>();
      if (!contract::hexKey(edition.c_str()) || !brief::timestamp(cutoff.c_str())) return false;
    }
  }
  if (!reserves::restore(session,balance,[&](const char *value,int amount) {
    return device::validToken(value,amount,&held);
  })) return false;
#ifdef SMARTTHING_CROWPANEL
  if (!giveaway::restore(session,held)) return false;
#endif
  if (!tender::restore(session,batchMask)) return false;
  tenderAmount=balance; // An early receipt can only represent a single credit.
  panel::standaloneHeader=standalone=true;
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
#ifdef SMARTTHING_CROWPANEL
  if (!session["qrFunding"].isUnbound()) {
    if (!topup::pending(session["qrFunding"])) return false;
    stage=session["phase"]=="answer"?Stage::Done:Stage::Ready;
    draw("OakGate top-up","Recovering saved QR request. Do not pay again.");
    return true;
  }
#endif
  if (session["phase"]=="poll" && balance==1 && contract::hexKey(ticket.c_str()) && answer.length()) {
    stage=Stage::Poll;
    draw("Pending","Check the existing payment receipt.","Check receipt");
  } else if (session["phase"]=="pending" && balance) {
    if (session["body"].as<String>()!=body || (world && body.length()!=brief::bodySize) || (balance>1 && !contract::hexKey(offer.c_str()))) return false;
    stage=Stage::Retry;
    draw("Recover",session["gdeltPending"].as<bool>()?String("Resume the saved GDELT briefing."):question.substring(0,160),"Resume purchase",funds());
  } else if (session["phase"]=="answer" && answer.length()) showAnswer();
  else if (session["phase"]=="ready") {
    stage=Stage::Ready;
    if (monitor) showBlock();
    else if (world) showBrief();
    else if (chatter) showChat();
    else draw(modeTitle(),question.substring(0,160),"Check offer",funds());
  } else return false;
  return true;
}

bool checkpoint(const char *phase) {
  session["phase"]=phase;
  tender::checkpoint(session,strcmp(phase,"pending")==0?batchMask:0);
  session["mode"]=modeName();
  if (world) {
    session["timezone"]=zone;
    session["briefTen"]=tenMinuteBrief;
    if (dailyMix) session["dailyMix"]=true;
    else session.remove("dailyMix");
    if (tenMinuteBrief) {
      if (session["briefTick"].isUnbound()) session["briefTick"]=0;
      if (session["mixSeed"].isUnbound()) session["mixSeed"]=esp_random();
      if (session["mixStep"].isUnbound()) session["mixStep"]=0;
    }
    if (session["briefSlot"].isUnbound()) session["briefSlot"]=0;
    session["edition"]=edition;
    session["cutoff"]=cutoff;
    if (session["edition"].as<String>()!=edition || session["cutoff"].as<String>()!=cutoff ||
        session["timezone"].as<String>()!=zone) return false;
  }
  if (chatter) {
    session["chatTopic"]=String(chat.topic.c_str());
    session["chatPaused"]=chat.paused;
    session["chatTurn"]=chat.turn;
    if (session["chatTopic"]!=chat.topic.c_str() || !session["chatPaused"].is<bool>() ||
        session["chatPaused"].as<bool>()!=chat.paused ||
        !session["chatTurn"].is<int>() || session["chatTurn"].as<int>()!=chat.turn) return false;
  } else {
    session.remove("chatTopic");
    session.remove("chatPaused");
    session.remove("chatTurn");
  }
  session["hourly"]=hourly;
  session["question"]=question;
  session["amount"]=balance;
  session["token"]=String(token);
  session["key"]=key;
  session["quote"]=offer;
  session["body"]=body;
  if (world && session["quote"].as<String>()!=offer) return false;
  session["ticket"]=ticket;
  session["answer"]=answer;
  if (!contract::hexKey(session["slot"]) || session["token"].as<String>()!=token || session["body"].as<String>()!=body || session["question"].as<String>()!=question ||
      session["answer"].as<String>()!=answer || session["key"].as<String>()!=key) return false;
  return store.save(session);
}

void rejectStorage() {
  storageReady=false;
  panel::refillLink=false;
  stage=Stage::Blocked;
  draw("Storage error","Session paused. Restart to read the saved state. Do not erase flash or load a replacement token.");
}

// Explicit USB maintenance only. Never auto-abandon a pending request.
String recoveryNonce;
uint32_t recoveryTime=0;
recovery::Plan reviewed;
void recoverBatch(const JsonDocument &command) {
  bool apply=command["cmd"]=="recover_apply";
  bool confirmed=apply && recoveryNonce.length()==64 &&
                 command["nonce"]==recoveryNonce && millis()-recoveryTime<120000;
  recoveryNonce="";
  if (!standalone || !storageReady || !displayReady || nearby::active ||
      stage!=Stage::Retry || !batchMask || session["phase"]!="pending" ||
      (apply && !confirmed)) {
    Serial.println("RECOVERY locked");
    return;
  }
  recovery::Plan fresh;
  if (!recovery::check(session,fresh)) {
    Serial.println("RECOVERY unresolved");
    return;
  }
  if (!apply) {
    reviewed=fresh;
    recoveryNonce=device::randomId();
    recoveryTime=millis();
    Serial.printf("RECOVERY keep %d quarantine %d mask %u %s\n",fresh.keep,fresh.quarantine,
                  fresh.spent,recoveryNonce.c_str());
    return;
  }
  if (fresh.spent!=reviewed.spent || fresh.keep!=reviewed.keep ||
      fresh.quarantine!=reviewed.quarantine) {
    Serial.println("RECOVERY changed");
    return;
  }
  JsonDocument next;
  if (!recovery::prepare(session,fresh,device::randomId().c_str(),next) ||
      !store.archivePending(session)) {
    Serial.println("RECOVERY unchanged");
    return;
  }
  // After a write attempt, reload only from durable storage, even on error.
  bool saved=store.save(next);
  Serial.println(saved?"RECOVERY saved":"RECOVERY verify");
  Serial.flush();
  delay(250);
  ESP.restart();
}

#ifdef SMARTTHING_CROWPANEL
bool configureFloat(const JsonDocument &d) {
  // A switch ends the previous budget. Return an undisclosed note to
  // operating funds in the same checkpoint or refuse the switch.
  if (giveaway::available(session)) {
    String note=session["float"]["note"].as<String>();
    if (!device::validToken(note.c_str(),1)) return false;
    if (!balance) {
      balance=1;
      strlcpy(token,note.c_str(),sizeof(token));
      key=device::randomId();
    } else if (!reserves::append(session,note.c_str(),1)) return false;
  }
  session.remove("float");
  if (!d["float"].isUnbound()) {
    session["float"]["left"]=d["float"]["left"];
    session["float"]["floor"]=d["float"]["floor"];
  }
  return !session.overflowed();
}
#endif

void load(char *data) {
  JsonDocument d;
  if (deserializeJson(d,data)) return;
  if (!d["float"].isUnbound() && !supportsBrief) { Serial.println("REJECT"); return; }
#ifdef SMARTTHING_CROWPANEL
  if (!session["qrFunding"].isUnbound() && d["cmd"]!="hello" && d["cmd"]!="balances" &&
      d["cmd"]!="status" && d["cmd"]!="refill_status" && d["cmd"]!="mode") {
    Serial.println("REJECT"); return;
  }
  if (d["cmd"]=="float_probe") { Serial.println("FLOAT 1"); return; }
  if (!d["float"].isUnbound() && (d["mode"]!="chatterbox" || !giveaway::configured(d["float"]) ||
      d["float"]["left"]==0)) { Serial.println("REJECT"); return; }
  if (((d["cmd"]=="switch" || d["cmd"]=="forget" || d["cmd"]=="load") &&
       (giveaway::held(session) || giveaway::pending(session))) ||
      ((d["cmd"]=="load" || d["cmd"]=="forget") && giveaway::available(session))) {
    Serial.println("REJECT"); return;
  }
#endif
  if (d["cmd"]=="recover_check" || d["cmd"]=="recover_apply") return recoverBatch(d);
  if (d["cmd"]=="hello") {
    Serial.println("SMARTTHING/3");
    Serial.println(displayReady ? panel::displayId() : "DISPLAY ERROR");
    return;
  }
  if (d["cmd"]=="refill_status") {
    Serial.println(canRefill()?(room()?"REFILL ready":"REFILL full"):"REFILL unavailable");
    return;
  }
  if (d["cmd"]=="balances" && storageReady && standalone) {
    Serial.printf("ACTIVE %d RESERVE %d COUNT %u\n",balance,reserve(),unsigned(reserves::list(session).size()));
    return;
  }
  if (showingFunds && d["cmd"]!="status" && d["cmd"]!="mode" && d["cmd"]!="schedule" &&
      d["cmd"]!="modes" && d["cmd"]!="trivia" && d["cmd"]!="chatterbox") { Serial.println("REJECT"); return; }
  if (d["cmd"]=="mode") {
    Serial.print("MODE ");
    Serial.println(modeName());
    return;
  }
  if (supportsBrief && d["cmd"]=="daily_probe") {
    Serial.println("DAILY MIX 1");
    return;
  }
  if (tenMinuteBrief && d["cmd"]=="daily_status") {
    Serial.printf("DAILY %d LAST %d PENDING %d\n",dailyMix,session["cardDay"] | 0,session["dailyPending"].as<bool>());
    return;
  }
  if (supportsBrief && d["cmd"]=="brief_routes") {
    Serial.println("SCHEDULE STANDARD MANUAL GDELT");
    return;
  }
  if (supportsBrief && d["cmd"]=="brief_interval") {
    Serial.println("BRIEF MIX 600");
    return;
  }
#ifdef SMARTTHING_CROWPANEL
  // One screen only. Leave the persisted turn, news flag and clock slot alone.
  if (d["cmd"]=="mix_block") {
    if (!tenMinuteBrief || !storageReady || !canRefill() || !clockReady() ||
        WiFi.status()!=WL_CONNECTED) { Serial.println("REJECT"); return; }
    clockShown=true;
    mixBlockChecked=false;
    if (showMixBlock("")) {
      Serial.printf("BLOCK %lu",static_cast<unsigned long>(latest.height));
      if (d["price"]==true) Serial.printf(" %s",*blockQuote?blockQuote:"USD unavailable");
      if (d["price"]==true && *blockQuote) Serial.print(" mempool.space");
      Serial.println();
    }
    else Serial.println("BLOCK unavailable");
    return;
  }
#endif
  if (tenMinuteBrief && d["cmd"]=="mix_status") {
    Serial.printf("MIX %u NEXT %s\n",mixStep(),mix::title(mix::kind(mix::advance(mixStep()))));
    return;
  }
  if (supportsBrief && world && d["cmd"]=="brief_status") {
    Serial.printf("WIFI %d CLOCK %d EDITION %d\n",WiFi.status()==WL_CONNECTED,clockReady(),answer.length()>0);
    return;
  }
  if (supportsBrief && d["cmd"]=="brief") {
    Serial.println("BRIEF 1");
    return;
  }
  if (d["cmd"]=="blockmonitor") {
    Serial.println("BLOCKMONITOR 600");
    return;
  }
  if (d["cmd"]=="chatterbox") {
    Serial.printf("CHATTERBOX %u\n",unsigned(modes::chatSeconds));
    return;
  }
  if (d["cmd"]=="trivia") {
    Serial.println("TRIVIA hourly");
    return;
  }
  if (d["cmd"]=="countdown") {
    Serial.printf("NEXT %lu\n",static_cast<unsigned long>(nextTurnSeconds()));
    return;
  }
  if (d["cmd"]=="schedule") {
    if (chatter) {
      if (chat.paused || !balance) Serial.println(chat.paused?"PAUSED":"UNFUNDED");
      else Serial.printf("CHATTERBOX %u\n",unsigned(modes::chatSeconds));
      return;
    }
    Serial.println(monitor?"BLOCKMONITOR 600":world && standalone?(tenMinuteBrief?"MIX 600":"BRIEF 06 12 18"):hourly && standalone && balance?"HOURLY":"MANUAL");
    return;
  }
  if (d["cmd"]=="modes") {
    Serial.println("MODES why haiku");
    return;
  }
  if (d["hourly"]==true && (d["mode"]!="trivia" ||
      (d["cmd"]!="switch" && !(d["standalone"] | false)))) {
    Serial.println("REJECT"); return;
  }
  if (d["cmd"]=="switch") {
    // Never mutate an in-flight body, ticket, quote or recovery key.
    const char *seed=d["question"];
    if (!standalone || !displayReady || !storageReady ||
        (stage!=Stage::Ready && stage!=Stage::Done) ||
        (session["phase"]!="ready" && session["phase"]!="answer") ||
        (!validMode(d.as<JsonVariantConst>())) ||
        !plain(seed,160) || strcasestr(seed,"cashu") || !*seed) {
      Serial.println("REJECT"); return;
    }
#ifdef SMARTTHING_CROWPANEL
    if (!configureFloat(d)) {
      Serial.println("REJECT");
      if (session.overflowed()) rejectStorage();
      return;
    }
#endif
    selectMode(d.as<JsonVariantConst>());
    if (tenMinuteBrief) session["showNews"]=false;
    question=seed;
    answer=change=ticket=offer="";
    page=0;
    makeBody();
    if (!checkpoint("ready")) { Serial.println("REJECT"); return rejectStorage(); }
    stage=Stage::Ready;
    Serial.println("LOADED");
    if (monitor) return showBlock();
    if (chatter) return showChat();
    if (world) return showBrief();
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
    if (!store.forgetArchive()) { Serial.println("REJECT"); return; }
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
      bool busy=balance>0;
#ifdef SMARTTHING_CROWPANEL
    busy=busy || giveaway::available(session) || giveaway::pending(session);
#endif
    Serial.print(busy?"BUSY ":"SLOT ");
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
  if (d["mode"]=="chatterbox" && (!local || pending || !d["answer"].isUnbound() ||
      !plain(q,160) || strcasestr(q,"cashu"))) {
    Serial.println("REJECT"); return;
  }
  if (d["mode"]=="blockmonitor" && (!local || amount || pending || !d["answer"].isUnbound())) {
    Serial.println("REJECT"); return;
  }
  if (d["mode"]=="brief" && (!local || pending || !d["answer"].isUnbound())) {
    Serial.println("REJECT"); return;
  }
  if (!displayReady || !storageReady || balance || stage==Stage::Blocked ||
      (!d["mode"].isUnbound() && !validMode(d.as<JsonVariantConst>())) ||
      (local && (d["slot"].as<String>()!=session["slot"].as<String>() || (amount>0 && !device::validToken(t,amount)))) ||
      !ssid || !*ssid || strlen(ssid)>32 || !pass || strlen(pass)>63 ||
      !plain(q,380) || strcasestr(q,"cashuB") || strcasestr(q,"cashuA") || !plain(t,8192,true) ||
      amount<0 || amount>credit::maxTopUp || (amount>0)!=bool(*t) ||
      (pending && (!amount || (amount>1 && !contract::hexKey(saved)))) ||
      (*t && (!contract::hexKey(d["key"]) || strncmp(t,"cashuB",6) || strlen(t)<40 ||
       strspn(t,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_=")!=strlen(t)))) {
    Serial.println("REJECT");
    return;
  }
  selectMode(d.as<JsonVariantConst>());
  batchMask=0;
  panel::standaloneHeader=standalone=local;
  strlcpy(token,t,sizeof(token));
  question=q;
  balance=amount;
  key=d["key"] | "";
  offer=pending && amount>1?saved:"";
  answer=change=ticket="";
  makeBody();
  if (standalone) {
#ifdef SMARTTHING_CROWPANEL
    if (!configureFloat(d)) { Serial.println("REJECT"); return rejectStorage(); }
#endif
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
  if (monitor) return showBlock();
  if (world) return showBrief();
  if (chatter) return showChat();
  draw(pending?"Recover":modeTitle(),question.substring(0,160),
       pending?"Resume purchase":"Check offer",standalone || balance?funds():"No token loaded");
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
  panel::refillLink=false;
  stage=Stage::Blocked;
  draw("Session paused","Restart this board and run tools/load.py --resume with the same journal. Never load a second token.");
}

void showChat(const String &notice) {
  const bool replied=stage==Stage::Done;
  const String &line=notice.length()?notice:(replied?answer:question);
  if (notice.length()) page=0;
  const String note=funds();
  if (chat.awaitingDisplay && !chat.paused && balance) panel::countdownSeconds=modes::chatSeconds;
#ifdef SMARTTHING_CROWPANEL
  if (giveaway::pending(session))
    return draw("Split pending","Operating credits locked. Retry the same split within 24 hours. Check Wi-Fi.","Retry split");
  panel::floatLabel=giveaway::held(session)?"EXIT  Check delivery":
    giveaway::offered(session)?"EXIT  Collect 1":"";
  panel::paperChat(notice.length()?"Status":replied?chat.lastSpeaker():"Topic",line,page,
                   !balance?"Top up":chat.paused?"Resume":"Pause",note,chat.paused,balance>0);
#else
  const String title=replied?String("Chatterbox / ")+chat.lastSpeaker():"Chatterbox";
  draw(title,line,!balance?"Top up":chat.paused?"Resume":"Pause",note,false,nullptr,false,page);
#endif
  if (panel::healthy()) chat.displayed(millis());
}

void showAnswer() {
  if (world) return showBrief();
  stage=Stage::Done;
  if (chatter) return showChat();
  std::string lines[3];
  poemFits=haiku && modes::verses(answer.c_str(),lines);
  bool more=!poemFits && (page+1)*126<answer.length();
  String excerpt=answer.substring(page*126,(page+1)*126);
  if (haiku) excerpt.replace('\n',' ');
  const char *next=trivia?"Next fact  -  1 credit":haiku?"Next haiku  -  1 credit":"Why?  -  1 credit";
  draw(trivia || haiku?modeTitle():"Answer",excerpt,
       more?"Next page":balance?next:standalone?"Top up":"Done",funds(),!more && balance,
       poemFits?lines:nullptr,true);
  reviewTime=millis();
}

#ifdef SMARTTHING_CROWPANEL
void prepareFloat() {
  auto result=giveaway::prepare(session,store);
  if (result==giveaway::Result::Storage) return rejectStorage();
  if (result==giveaway::Result::Saved) {
    balance=session["amount"];
    strlcpy(token,session["token"].as<const char*>(),sizeof(token));
  }
  showAnswer();
}

void endCollection(const String &message) {
  draw("Collection",message);
  delay(2500);
  ESP.restart();
}

void beginCollection() {
  if (!giveaway::held(session) && !giveaway::offered(session)) return;
  panel::refillLink=false;
  panel::countdownSeconds=0;
  if (giveaway::held(session)) {
    draw("Delivery","Checking OakGate for a confirmed wallet credit.");
    if (giveaway::confirmed(session)) {
      giveaway::delivered(session);
      if (!store.save(session)) return rejectStorage();
      draw("Credit received","OakGate confirmed delivery of one credit.");
      delay(1800);
      return showChat();
    }
  }
  draw("Collect 1 credit","OakGate > Receive via Bluetooth. Keep both screens open.","","EXIT  Cancel");
  if (!panel::healthy()) return;
  WiFi.mode(WIFI_OFF);
  if (!giveaway::begin(session)) endCollection("Bluetooth unavailable.");
}
void collect() {
  namespace g=giveaway;
  auto action=panel::input().action;
  if (g::published) {
    if ((g::readOnce && millis()-g::started>6000) || millis()-g::started>90000)
      endCollection("Delivery held. Use EXIT to check OakGate or resume with the same wallet.");
    return;
  }
  if (action==Action::Back || g::invalid || millis()-g::started>120000)
    return endCollection("Collection closed. No new credit released.");
  if (!g::ready) return;
  auto recipient=g::hex(g::target,81);
  if (!g::matching) {
    if (g::held(session) && session["float"]["recipient"]!=recipient.c_str())
      return endCollection("Only the original OakGate ticket can resume this delivery.");
    auto binding=g::binding();
    String code=nearby::fingerprint((const uint8_t*)binding.data(),binding.size(),8);
    if (code.length()!=16) return endCollection("Invalid ticket.");
    draw("Check OakGate",code+"   Match all 16 characters before releasing one Inference Credit.",
         "Give 1 credit","EXIT  Cancel");
    g::matching=true;
    return;
  }
  if (action!=Action::Primary || !panel::healthy()) return;
  if (!g::held(session)) {
    if (!g::seal(session["float"]["note"])) return endCollection("Invalid ticket.");
    if (!g::reserve(session,recipient,g::hex(g::packet,g::length)) || !store.save(session)) {
      storageReady=false;
      return endCollection("Storage error. Restarting without sending.");
    }
  }
  g::started=millis();
  g::published=true;
  draw("Delivery held","Keep OakGate open. Only wallet confirmation completes delivery.");
}
#endif

void settleLocal(bool collection=false) {
  // Keep the last durable pending request until the replacement is verified.
  if (balance<1 || tenderAmount<balance || (tenderAmount>1 &&
      !uniqueRefill(change.c_str(),tenderAmount-1)) ||
      (tenderAmount==1 && change.length())) return rejectStorage();
  if (!collection) answer.trim();
  if (!collection && (!answer.length() || strcasestr(answer.c_str(),"cashuB") || strcasestr(answer.c_str(),"cashuA"))) {
    return rejectStorage();
  }
  if (world) { edition=cutoff=""; question=brief::prompt; }
  else if (chatter) {
    question=answer.substring(0,320);
    chat.advance();
  }
  else if (trivia) question=modes::topic(esp_random(),question.c_str());
  else if (haiku) question=modes::nextPoem(answer.c_str()).c_str();
  else question="Why is this so? Explain the underlying cause of: " + answer.substring(0,320);
  if (!tender::consume(session,batchMask)) return rejectStorage();
  batchMask=0;
  balance=tenderAmount-1;
  // Promote in the same durable checkpoint as the final settled response.
  if (!balance && reserve() && !reserves::promote(session,change,balance,
      [](const char *value,int n){ return device::validToken(value,n); })) return rejectStorage();
  memset(token,0,sizeof(token));
  strlcpy(token,change.c_str(),sizeof(token));
  key=device::randomId();
  ticket=offer=change="";
  makeBody();
  if (collection) session.remove("dailyPending");
  if (world) session.remove("gdeltPending");
  if (!checkpoint(collection && !answer.length()?"ready":"answer")) return rejectStorage();
  if (collection) return showBrief("Daily collection saved. 1 credit spent.");
  page=0;
#ifdef SMARTTHING_CROWPANEL
  if (chatter && (tenderAmount>1 || giveaway::available(session)) &&
      giveaway::eligible(session)) return prepareFloat();
#endif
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
      panel::refillLink=false;
      stage=Stage::Blocked;
      return draw("Needs review","Check the purchase with Clear402 before using this token again.");
    }
  }
  draw("Pending","Waiting for the gateway receipt. Check again without paying twice.","Check receipt");
}

void check(bool paid,bool collection=false) {
  recoveryNonce="";
  if (monitor) return;
  panel::refillLink=false;
  bool retry=stage==Stage::Retry;
  const bool manual=world && (!paid || stage==Stage::Review);
  const auto route=brief::route(retry,session.as<JsonVariantConst>(),manual,collection);
  const bool gdelt=route==brief::Route::Gdelt;
  collection=route==brief::Route::Collection;
  if (collection && (!dailyMix || !paid || !standalone)) return;
  const time_t manualStart=world && paid && stage==Stage::Review ? time(nullptr) : 0;
  if (chatter && paid) chat.beginTurn();
  if (trivia && hourly) triviaSchedule.onRequest(millis(),paid,retry);
  draw("Connecting","Checking Wi-Fi, clock and the one-credit Clear402 offer.");
  if (!panel::healthy()) return;
  String current;
  tender::Plan plan;
  const int required=!standalone?0:(retry || stage==Stage::Review)?int(batchMask):-1;
  if ((world && !clockReady()) || !gateway::connect() ||
      !(world ? gateway::briefing(retry || (gdelt && paid),session,token,balance,required,plan,current,edition,cutoff,route)
              : gateway::quote(body,early,balance,current,session,token,required,plan)) ||
      ((retry || stage==Stage::Review) && current!=offer)) {
    if (chatter && !retry) return showChat("Wi-Fi or offer unavailable. No payment sent. Retry in 10 minutes.");
    if (gdelt && !retry) return showBrief("GDELT unavailable. No payment sent.");
    if (world && !retry) return showBrief("No purchase. Check time, Wi-Fi or report availability.");
    stage=retry?Stage::Retry:Stage::Ready;
    panel::refillLink=canRefill();
    panel::breakdown="";
    return draw("Check failed","Check Wi-Fi, time and the Clear402 offer. No payment sent on this attempt.",
                retry?"Retry same request":"Check offer");
  }
  if (world) {
    makeBody();
    if (body.length()!=brief::bodySize || (retry && session["body"].as<String>()!=body))
      return rejectStorage();
  }
  offer=current;
  batchMask=plan.mask;
  tenderAmount=plan.amount;
  if (!paid) {
    if (!balance) {
      if (world) return showBrief("Offer verified. MENU to add Inference Credits.");
      panel::refillLink=canRefill();
      panel::breakdown="";
      return draw("Offer verified","Clear Brazil Inference Credits. Load up to 100 credits.","Check again","No payment sent");
    }
    stage=Stage::Review;
    reviewTime=millis();
    if (world) return draw("Brief Now / GDELT","Headlines seen in the last 30 min. Next: "+nextBrief()+". EXIT cancels.",
                           "Confirm - 1 credit",funds(),true);
    return draw(trivia || haiku?modeTitle():"Mistral Small",question.substring(0,160),trivia?"Get fact  -  1 credit":haiku?"Write haiku  -  1 credit":"Answer  -  1 credit",funds(),true);
  }
  if (!balance) return;
  String batch;
  if (batchMask && (!batch.reserve(plan.length) || !tender::join(plan,session,token,batch))) {
    stage=retry?Stage::Retry:Stage::Ready;
    if (chatter && !retry) return showChat("Memory low. No payment sent. Retry in 10 minutes.");
    return draw("Memory low","No payment sent. Restart this board before retrying.",
                retry?"Retry same request":"Check offer");
  }
  if (standalone) {
    if (collection && !retry) session["dailyPending"]=true;
    if (gdelt && !retry) session["gdeltPending"]=true;
    if (!retry && !checkpoint("pending")) return rejectStorage();
  } else if (!authorized("prepare","proceed")) return pauseSession();
  stage=Stage::Retry;
  draw(collection?"Daily collection":gdelt?"GDELT / Nemotron":"Asking Mistral","Waiting for Clear402 to confirm payment.");
  JsonDocument result;
  int code=gateway::request(world?daily::purchasePath(route):gateway::chat,body,result,batchMask?batch.c_str():token,nullptr,key.c_str(),offer.c_str());
  if (code==409 || code==400) {
    panel::refillLink=false;
    stage=Stage::Blocked;
    return draw("Needs review","Token rejected or already bound. Check the original payment before using it again.");
  }
  if (world) {
    // Only an explicit pre-settlement refusal on the first attempt is safe to abandon.
    if (!retry && (code==410 || code==502) && result["error"]["code"]=="clear402_error") {
      batchMask=0;
      if (collection) session.remove("dailyPending");
      if (gdelt) session.remove("gdeltPending");
      edition=cutoff=offer=body="";
      if (!checkpoint(answer.length()?"answer":"ready")) return rejectStorage();
      return showBrief("No charge. Briefing unavailable.");
    }
#ifdef SMARTTHING_CROWPANEL
    if (collection) {
      if (code!=200 || !daily::receipt(result.as<JsonVariantConst>(),edition.c_str(),
              cutoff.substring(0,10).c_str(),tenderAmount,token))
        return draw("Unconfirmed","Resume this same collection before buying again.","Resume purchase");
      bool slot=!session["cardSlot"].as<bool>();
      if (!store.stageCards(slot,result["cards"].as<JsonArrayConst>()))
        return draw("Cache unavailable","Keep the saved purchase and resume it.","Resume purchase");
      if (tenderAmount>1) change=result["payment"]["change_token"].as<String>();
      result.clear();
      session["cardSlot"]=slot;
      session["cardDay"]=session["dailyAttempt"].as<int>();
      session["cardCursor"]=0;
      return settleLocal(true);
    }
#endif
    std::string lines;
    if (code!=200 || !brief::receipt(result.as<JsonVariantConst>(),edition.c_str(),cutoff.c_str(),
                                     tenderAmount,token,lines,gdelt))
      return draw("Unconfirmed","Resume this exact edition before buying another.","Resume purchase");
    if (tenMinuteBrief) session["showNews"]=true;
    answer=lines.c_str();
    if (answer.length()!=lines.size()) return rejectStorage();
    if (tenderAmount>1) change=result["payment"]["change_token"].as<String>();
    queuedBrief=tenMinuteBrief
      ? brief::intervalAfterManual(manualStart,time(nullptr),session["briefTick"] | 0)
      : brief::afterManual(manualStart,time(nullptr),session["briefSlot"] | 0);
    return settleLocal();
  }
  auto outcome=contract::assess(result.as<JsonVariantConst>(),early,tenderAmount,token);
  if (code!=200 || outcome==contract::Outcome::Invalid) {
    return draw("Unconfirmed","Keep the same payment and question. Resume this purchase to retry.","Retry same request");
  }
  answer=result["choices"][0]["message"]["content"].as<String>();
  for (size_t i=0; i<answer.length(); ++i)
    if ((answer[i]<32 || answer[i]>126) && !(haiku && answer[i]=='\n')) answer.setCharAt(i,' ');
  if (tenderAmount>1) change=result["payment"]["change_token"].as<String>();
  if (outcome==contract::Outcome::Settled) return settle();
  ticket=result["ticket"].as<String>();
  if (standalone && !checkpoint("poll")) return rejectStorage();
  draw("Confirming","Checking the payment receipt.");
  waitForReceipt();
}

// BLE has a separate, short-lived receive window. Reboot releases the radio
// and all ephemeral state before Wi-Fi/TLS or payment recovery can run again.
void closeNearby(const String &reason) {
  draw("Top up",reason);
  delay(2400);
  ESP.restart();
}

#ifdef SMARTTHING_CROWPANEL
bool qrRoom();
#endif
void showFunds() {
  showingFunds=true;
  fundsTime=millis();
  panel::refillLink=false;
#ifdef SMARTTHING_CROWPANEL
  panel::qrLink=qrRoom();
  panel::floatStatus="";
  if (session["float"].is<JsonObject>()) {
    panel::floatStatus=giveaway::held(session)?"Held 1":giveaway::available(session)?"Float 1":"Float 0";
    panel::floatStatus+=" / budget "+String(session["float"]["left"].as<int>());
  }
#endif
  panel::drawFunds(balance,reserve(),reserves::list(session).size(),reserves::slots,room());
}

void hideFunds() {
  showingFunds=false;
  if (monitor) showBlock();
  else if (chatter) showChat();
  else if (stage==Stage::Done) showAnswer();
  else if (world) showBrief();
  else draw(modeTitle(),question.substring(0,160),"Check offer",funds());
}

#ifdef SMARTTHING_CROWPANEL
bool qrVisible=false;
uint32_t lastPoll=0;
String qrMessage;

bool qrRoom() {
  return canRefill() && (!balance || reserves::fits(session,topup::noteLimit)) &&
         measureJson(session)+topup::noteLimit+512<24576 && !giveaway::held(session);
}

void qrNotice(const String &message) {
  if (!qrVisible && message==qrMessage) return;
  qrVisible=false;
  qrMessage=message;
  draw("OakGate top-up",message);
}

void startQR() {
  showingFunds=false;
  panel::refillLink=false;
  draw("OakGate top-up","Getting a request for 1 Inference Credit...");
  JsonDocument job,reply;
  if (!topup::create(job,reply) ||
      !topup::validCode(reply["request"],job["quote"])) {
    draw("QR unavailable","No code displayed. Check Wi-Fi or use Bluetooth.");
    delay(2000);
    return showFunds();
  }
  // No payer can see the code until the entire private claim is durable.
  if (!session["qrFunding"].set(job) || !store.save(session)) return rejectStorage();
  lastPoll=millis();
  qrVisible=topup::showCode(reply["request"],job["expires"].as<time_t>());
  if (!qrVisible) qrNotice("Waiting for this request to expire. Do not pay.");
}

void checkQR() {
  const auto saved=session["qrFunding"].as<JsonVariantConst>();
  if (!topup::pending(saved)) return rejectStorage();
  if (qrVisible && (panel::input().action==Action::Back || time(nullptr)>=saved["expires"].as<int64_t>()))
    qrNotice("Checking this request until settlement or expiry. Do not pay again.");
  if (millis()-lastPoll<5000) return;
  lastPoll=millis();
  JsonDocument result;
  if (!funding::call(String(topup::quotePath)+"/"+saved["quote"].as<const char*>(),
                   result,nullptr,nullptr,saved["secret"])) {
    lastPoll=millis();
    return qrNotice("Connection interrupted. Retrying the saved request. Do not pay again.");
  }
  const auto progress=topup::state(result.as<JsonVariantConst>(),saved);
  if (progress==topup::State::Waiting) {
    if (!qrVisible) qrNotice("Checking this request until settlement or expiry. Do not pay again.");
    return;
  }
  if (progress==topup::State::Expired) {
    session.remove("qrFunding");
    if (!store.save(session)) return rejectStorage();
    qrNotice("Request expired. No credit added.");
    delay(2200);
    return hideFunds();
  }
  if (progress==topup::State::Invalid)
    return qrNotice("Unexpected response. Keeping the saved request. Do not pay again.");
  qrNotice("Payment in transit. Saving 1 Inference Credit. Do not pay again.");
  if (progress==topup::State::Detected) return;
  JsonDocument claim;
  claim["quote"].set(saved["quote"]);
  result.clear();
  if (!funding::call(topup::claimPath,result,&claim,saved["retry"],saved["secret"]) ||
      !topup::claimed(result.as<JsonVariantConst>(),saved) ||
      !uniqueRefill(result["token"],1))
    return qrNotice("Claim not confirmed. Retrying the same request. Do not pay again.");
  // Save the credit and remove the pending claim in the SAME authenticated write.
  if (!topup::apply(session,result.as<JsonVariantConst>(),device::randomId().c_str()) ||
      !store.save(session)) return rejectStorage();
  qrNotice("Received 1 credit. New balance: "+String(session["amount"].as<int>()+reserve())+". Restarting...");
  delay(2400);
  ESP.restart();
}
#endif

void beginNearby() {
  showingFunds=false;
  panel::refillLink=false;
  draw("Bluetooth","Starting a private receive session...");
  WiFi.mode(WIFI_OFF);
  if (!nearby::begin()) return closeNearby("Bluetooth unavailable. Restarting.");
  panel::drawPairing(nearby::code);
}

void receiveNearby() {
  using namespace nearby;
  const auto input=panel::input();
  if (saved.load()) {
    if (millis()-started>8000) ESP.restart();
    return;
  }
  if (millis()-started>120000) return closeNearby("Timed out. No refill saved.");
  if (!confirmed && finished.load()) {
    if (!nearby::open()) return closeNearby("Invalid refill. No credits added.");
    String hash=fingerprint((const uint8_t*)incoming.c_str(),incoming.length(),32);
    if (balance && !reserves::fits(session,incoming.length()))
      return closeNearby("Reserve storage full. Keep this token in OakGate.");
    if (hash.length()!=64 || session["lastRefill"]==hash || !uniqueRefill(incoming.c_str(),amount))
      return closeNearby("Already received. No credits added.");
    confirmed=true;
    reviewTime=millis();
    panel::drawReceipt(amount,fingerprint(receipt,16,4));
    return;
  }
  if (input.wakeOnly || input.action==Action::None ||
      input.action==Action::Previous || input.action==Action::Next) return;
  if (confirmed && millis()-reviewTime<1200) return;
  if (!confirmed || input.action!=Action::Primary) return closeNearby("Cancelled. No credits added.");
  if (!canRefill()) return closeNearby("Refill no longer available.");
  session["lastRefill"]=fingerprint((const uint8_t*)incoming.c_str(),incoming.length(),32);
  if (balance) {
    if (!reserves::append(session,incoming.c_str(),amount) || !store.save(session))
      return closeNearby("Storage uncertain. Check balance before retrying.");
  } else {
    balance=amount;
    strlcpy(token,incoming.c_str(),sizeof(token));
    key=device::randomId();
    ticket=offer=change="";
    makeBody();
    if (!checkpoint(answer.length()?"answer":"ready"))
      return closeNearby("Storage uncertain. Check balance before retrying.");
  }
  started=millis();
  saved.store(true);
  draw("Credits saved",String(balance+reserve())+" credits on device. Restarting...");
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
  if (displayReady && !panel::healthy()) {
    displayReady=false;
    storageReady=false;
    stage=Stage::Blocked;
  }
#ifdef SMARTTHING_CROWPANEL
  if (giveaway::active) {
    if (!displayReady) ESP.restart();
    collect();
    delay(20);
    return;
  }
#endif
#ifdef SMARTTHING_CROWPANEL
  if (!session["qrFunding"].isUnbound()) {
    usb();
    if (displayReady && storageReady) checkQR();
    delay(20);
    return;
  }
#endif
  if (nearby::active) { receiveNearby(); delay(20); return; }
  usb();
  if (!displayReady) { delay(50); return; }
  if (stage==Stage::Review && millis()-reviewTime>45000) {
    stage=Stage::Ready;
    if (world) showBrief();
    else draw(modeTitle(),question.substring(0,160),"Check offer",funds());
  }
  const auto input=panel::input();
  if (showingFunds) {
    if (input.wakeOnly) { delay(20); return; }
    if (millis()-fundsTime>45000 || input.action==Action::Header || input.action==Action::Back) return hideFunds();
#ifdef SMARTTHING_CROWPANEL
    if (input.action==Action::Next && millis()-fundsTime>=700 && qrRoom()) return startQR();
#endif
    if (input.action==Action::Primary && millis()-fundsTime>=700) {
      if (room() && canRefill()) return beginNearby();
      return hideFunds();
    }
    delay(20);
    return;
  }
  if (monitor) {
    if (standalone && storageReady && stage==Stage::Ready) {
      if (!input.wakeOnly && input.action==Action::Header) return showFunds();
      updateBlock();
    }
    delay(20);
    return;
  }
  if (chatter && standalone && storageReady && (stage==Stage::Ready || stage==Stage::Done)) {
#ifdef SMARTTHING_CROWPANEL
    if (giveaway::pending(session)) {
      if (input.action==Action::Primary) return prepareFloat();
      delay(20);
      return;
    }
    if (input.action==Action::Back) return beginCollection();
#endif
    if (!input.wakeOnly && input.action==Action::Header) return showFunds();
#ifdef SMARTTHING_CROWPANEL
    // Unlike touch targets, physical keys still fire at either end of the reply.
    if (input.action==Action::Previous || input.action==Action::Next) {
      int step=input.action==Action::Previous?-1:1;
      if (panel::PaperPage::canMove(page,panel::paperPages,step)) {
        page+=step;
        return showChat();
      }
    }
#else
    if (!input.wakeOnly && input.action==Action::Previous) { --page; return showChat(); }
    if (!input.wakeOnly && input.action==Action::Next) { ++page; return showChat(); }
#endif
    if (!input.wakeOnly && input.action==Action::Primary) {
      if (!balance) return showFunds();
      chat.toggle();
      if (!checkpoint(stage==Stage::Done?"answer":"ready")) return rejectStorage();
      return showChat();
    }
    if (chat.due(millis(),balance)) {
#ifdef SMARTTHING_CROWPANEL
      if (giveaway::held(session) && giveaway::confirmed(session)) {
        giveaway::delivered(session);
        if (!store.save(session)) return rejectStorage();
      }
#endif
      return check(true);
    }
    if (panel::hasCountdown()) panel::tickCountdown(nextTurnSeconds());
    delay(20);
    return;
  }
  if (world && standalone && storageReady &&
      (stage==Stage::Ready || stage==Stage::Done || stage==Stage::Review)) {
    bool synced=clockReady();
    if (dailyMix && stage!=Stage::Review && balance && WiFi.status()==WL_CONNECTED) {
      int day=daily::due(localClock(),session["dailyAttempt"] | 0,synced);
      if (day) {
        // Reserve this date durably before any network I/O. Never catch up.
        session["dailyAttempt"]=day;
        if (!store.save(session)) return rejectStorage();
        stage=Stage::Ready;
        return check(true,true);
      }
    }
    const char *watermark=tenMinuteBrief?"briefTick":"briefSlot";
    const int last=session[watermark] | 0;
    int due=tenMinuteBrief?brief::intervalDue(time(nullptr),last,synced):brief::due(localClock(),last,synced);
    if (synced && queuedBrief>last && !due) due=queuedBrief;
    queuedBrief=0;
    if (due) {
      // Consume the local slot before network I/O, including offline/unfunded skips.
      session[watermark]=due;
      if (tenMinuteBrief) {
        mixBlockChecked=false;
        session["mixStep"]=mix::advance(mixStep());
        // The collection cursor counts the original five turns only.
        if (dailyMix && mix::kind(mixStep())!=mix::Block && session["cardSlot"].is<bool>())
          session["cardCursor"]=((session["cardCursor"] | 0u)+1)%160;
        session["showNews"]=false;
        if (session.overflowed()) return rejectStorage();
      }
      if (session[watermark].as<int>()!=due || !store.save(session)) return rejectStorage();
      if (tenMinuteBrief && mix::kind(mixStep())!=mix::News) return showBrief();
      if (!balance || WiFi.status()!=WL_CONNECTED) return showBrief("Scheduled edition skipped. Check Wi-Fi and credits.");
      stage=Stage::Ready;
      check(true);
      return;
    }
    if (stage!=Stage::Review && (synced!=clockShown ||
        (tenMinuteBrief && synced && !mixBlockChecked && mix::kind(mixStep())==mix::Block &&
         !session["showNews"].as<bool>() && WiFi.status()==WL_CONNECTED))) return showBrief();
  }
  // A scheduled request consumes this loop iteration, including any coincident tap.
  if (triviaSchedule.due(millis(),standalone && hourly && storageReady && trivia,balance,
                         stage==Stage::Ready || stage==Stage::Done)) {
    check(true);
    return;
  }
  if (input.wakeOnly) { delay(20); return; }
  if (panel::hasCountdown()) panel::tickCountdown(nextTurnSeconds());
  if (panel::refillLink && canRefill() && input.action==Action::Header) return showFunds();
  if (input.action==Action::Back) {
    if (stage==Stage::Guide) return welcome();
    if (stage==Stage::Review) {
      stage=Stage::Ready;
      if (world) return showBrief();
      return draw(modeTitle(),question.substring(0,160),"Check offer",funds());
    }
  }
  if (stage==Stage::Done && !world && !poemFits) {
    if (input.action==Action::Previous && page>0) { --page; return showAnswer(); }
    if (input.action==Action::Next && (page+1)*126<answer.length()) { ++page; return showAnswer(); }
  }
  if (input.action==Action::Primary) {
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
        if (world && balance) { check(false); break; }
        if (!world && !poemFits && (page+1)*126<answer.length()) { ++page; showAnswer(); }
        else if (!balance) {
          if (canRefill()) return showFunds();
          answer=""; welcome();
        }
        else if (millis()-reviewTime>=1000) check(true);
        break;
      default: break;
    }
  }
  delay(20);
}
