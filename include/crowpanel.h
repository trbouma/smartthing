#pragma once
#include <SPI.h>
#include "mix_block.h"
#include <GxEPD2_BW.h>

namespace panel {
// Elecrow CrowPanel 5.79" N8R8, two SSD1683 controllers.
constexpr int power=7, clk=12, mosi=11, cs=45, dc=46, rst=47, busy=48;
constexpr int keys[]={5,2,1,6,4}; // OK, MENU, EXIT, previous, next (controls.h)
using Driver=GxEPD2_579_GDEY0579T93;
static_assert(Driver::WIDTH==792 && Driver::HEIGHT==272,"Unexpected panel geometry");
GxEPD2_BW<Driver,Driver::HEIGHT> epd(Driver(cs,dc,rst,busy));
Buttons buttons;
bool sawBusy=false, fault=false;
bool healthy() { return !fault; }
void onBusy(const void*) {
  sawBusy=true;
  delay(1);
}

const char *displayId() { return "DISPLAY CROWPANEL"; }
const char *readyNote() { return "CrowPanel / Ready for USB"; }

bool begin() {
  if (ESP.getFlashChipSize()!=8*1024*1024) return false;
  for (int key:keys) pinMode(key,INPUT_PULLUP);
  pinMode(power,OUTPUT);
  digitalWrite(power,HIGH);
  delay(100);
  SPI.begin(clk,-1,mosi,cs);
  epd.init(0,true,10,false);
  epd.epd2.setBusyCallback(onBusy);
  epd.setRotation(0);
  epd.setTextWrap(false);
  return true;
}

Input input() {
  if (fault) return {Action::None,false,false};
  unsigned mask=0;
  for (unsigned i=0;i<5;++i) if (!digitalRead(keys[i])) mask|=1u<<i;
  return {buttons.sample(millis(),mask),mask!=0,false};
}

void label(int x,int y,int scale,const String& value,uint16_t color=GxEPD_BLACK) {
  epd.setTextSize(scale);
  epd.setTextColor(color);
  epd.setCursor(x,y);
  epd.print(value);
}

void center(int y,const String& s,int scale) {
  label((792-6*scale*int(s.length()))/2,y,scale,s);
}

void paintCountdown() {
  label(18,15,2,"Next "+String((countdownSeconds+59)/60)+" min");
}

void tickCountdown(uint32_t seconds) {
  if (fault || !seconds || (seconds+59)/60==(countdownSeconds+59)/60) return;
  countdownSeconds=seconds;
  epd.fillRect(16,8,136,32,GxEPD_WHITE);
  paintCountdown();
  sawBusy=false;
  epd.displayWindow(16,8,136,32);
  epd.powerOff();
  fault=!sawBusy || digitalRead(busy)==HIGH;
}

void frame(const String& title,const String& action,const String& note,bool pay=false) {
  epd.fillScreen(GxEPD_WHITE);
  if (hasCountdown()) paintCountdown();
  else label(18,15,2,"SMARTTHING");
  label(162,11,3,title);
  if (backLink) label(610,15,2,"EXIT  Back");
  else if (standaloneHeader && refillLink) label(610,15,2,"MENU  Top up");
  epd.drawFastHLine(18,43,756,GxEPD_BLACK);
  epd.drawFastHLine(18,204,756,GxEPD_BLACK);
  bool details=standaloneHeader && refillLink && breakdown.length();
  label(18,details?216:230,2,note);
  if (details) label(18,243,2,breakdown);
  if (action.length()) {
    if (pay) epd.fillRect(410,214,364,48,GxEPD_BLACK);
    else epd.drawRect(410,214,364,48,GxEPD_BLACK);
    label(422,230,2,"OK  "+action,pay?GxEPD_WHITE:GxEPD_BLACK);
  }
}

void present() {
  // A periodic full refresh clears accumulated ghosting. Countdown ticks use a separate partial window.
  static unsigned count=0;
  if (fault) return;
  sawBusy=false;
  epd.display(count++%10!=0);
  epd.powerOff();
  // Never trust stale controls if the controller did not respond or timed out.
  fault=!sawBusy || digitalRead(busy)==HIGH;
  buttons=Buttons{};
}

void draw(const String& title,const String& message,const String& action="",
          const String& note="",bool pay=false,const std::string *poem=nullptr,bool=false) {
  frame(title,action,note,pay);
  if (poem) {
    for (int i=0;i<3;++i) center(65+48*i,poem[i].c_str(),poem[i].size()>41?2:3);
  } else {
    int start=0,length=message.length();
    for (int y=56;start<length && y<=176;y+=30) {
      int end=min(length,start+42);
      if (end<length && message[end]!=' ') {
        int space=message.lastIndexOf(' ',end);
        if (space>=start+32) end=space;
      }
      label(18,y,3,message.substring(start,end));
      start=end;
      while (start<length && message[start]==' ') ++start;
    }
  }
  present();
}

void blockStats(const blockmonitor::Block &b,const String &mined) {
  if (b.height) {
    label(18,62,6,"#"+String(b.height));
    label(18,131,2,mined);
    label(18,166,2,"Hash ..."+String(b.suffix));
    label(400,63,3,String(b.transactions)+" transactions");
    label(400,111,3,String(b.bytes)+" bytes");
    label(400,159,3,String(b.weight)+" WU");
  } else center(108,"Latest Bitcoin block",3);
}

void blockScreen(const blockmonitor::Block &b,const String &mined,const String &status) {
  frame("Bitcoin Block Monitor","",status);
  blockStats(b,mined);
  label(452,230,2,"mempool.space / 10 min");
  present();
}

String floatStatus;
void drawFunds(int balance,int reserve,size_t count,size_t slots,bool room) {
  frame("Credits",room?"Receive via Bluetooth":"Back",room?"Clear Brazil":"Reserve full");
  label(18,70,3,"Active   "+String(balance));
  label(18,115,3,"Reserve  "+String(reserve));
  label(18,166,2,String(count)+" / "+String(slots)+" reserve tokens");
  if (floatStatus.length()) {
    label(416,87,3,"Operating "+String(balance+reserve));
    label(416,143,2,floatStatus);
  } else label(445,94,4,"Total "+String(balance+reserve));
  present();
}

void drawPairing(const String& code) {
  frame("Top up","Cancel","Expires in 2 minutes");
  center(72,"Match all 16 characters with OakGate",3);
  center(129,code,4);
  present();
}

void drawReceipt(int amount,const String& code) {
  frame("Check receipt","Accept credits","EXIT  Cancel");
  center(70,String(amount)+" credits. Match phone receipt",3);
  center(129,code,4);
  present();
}
}

namespace panel {
// Six 64-cell lines at 2x, with a dated header and no divider rules.
void briefFooter(const String &next,const String &credits,const String &notice,bool funded) {
  label(10,199,2,notice.length()?notice:"Next: "+next);
  label(10,224,2,credits);
  label(10,247,2,breakdown);
  label(404,228,2,funded?"OK  Brief Now - 1 credit":"OK  Check offer");
  present();
}

void mixBlock(const blockmonitor::Block &block,const String &mined,const String &status,
              const char *quote,const String &next,const String &credits,const String &notice,bool funded) {
  String upcoming="Next: "+next;
  mixblock::draw(epd,block,mined.c_str(),status.c_str(),quote,upcoming.c_str(),
                 credits.c_str(),notice.c_str(),funded);
  present();
}

void worldBrief(const String &text,const String &next,const String &credits,
                const String &notice,bool funded,bool tenMinute) {
  epd.fillScreen(GxEPD_WHITE);
  label(10,6,3,"WORLD BRIEF");
  int start=text.indexOf('\n');
  if (start>=0) label(228,10,2,text.substring(0,start));
  label(614,10,2,"MENU  Top up");
  if (start<0) {
    label(10,65,2,tenMinute?"Daily Mix / One credit per live news edition.":"06:00, 12:00 and 18:00 local time. One credit per edition.");
    label(10,95,2,"Brief Now buys a GDELT headline summary for 1 credit.");
  } else {
    ++start;
    for (int i=0;i<6 && start<int(text.length());i++) {
      int end=text.indexOf('\n',start);
      if (end<0) end=text.length();
      const String line=text.substring(start,end);
      int y=40+26*i;
      label(10,y,2,line);
      if (!(i%2)) label(11,y,2,line);
      start=end+1;
    }
  }
  briefFooter(next,credits,notice,funded);
}
}

#include "paper_chat.h"
#include "brief_mix.h"

namespace panel {
void localCard(unsigned step,mix::Card item,const String &next,const String &credits,
               const String &notice,bool funded) {

  epd.fillScreen(GxEPD_WHITE);
  label(10,8,3,"DAILY MIX");
  label(614,10,2,"MENU  Top up");
  chatLabel(396,27,FreeSansBold12pt7b,mix::title(mix::kind(step)),true);
  const int y=(*item.by?99:116)+(*item.second?0:20);
  chatLabel(396,y,FreeSerif18pt7b,item.first,true);
  if (*item.second) chatLabel(396,y+41,FreeSerif18pt7b,item.second,true);
  if (*item.by) chatLabel(396,175,FreeSansBold9pt7b,item.by,true);
  briefFooter(next,credits,notice,funded);
}
}
