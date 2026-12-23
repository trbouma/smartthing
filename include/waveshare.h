#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

namespace panel {
constexpr int width = 368, height = 448;
Arduino_ESP32QSPI bus(12, 11, 4, 5, 6, 7);
Arduino_Canvas *screen = nullptr;
Arduino_CO5300 *display = nullptr;
uint32_t lastActive=0;
bool dimmed=false;
ReplyPage visibleReply("",0,0);

uint8_t touch = 0;

// Both revisions share the QSPI address window and brightness commands.
// V1 uses SH8601 startup registers rather than the CO5300 pixel format.
class V1Panel : public Arduino_CO5300 {
 public:
  V1Panel() : Arduino_CO5300(&bus, -1, 0, false, panel::width, panel::height) {}
 protected:
  void tftInit() override {
    _bus->sendCommand(0x01);
    delay(200);
    _bus->sendCommand(0x11);
    delay(120);
    _bus->sendCommand(0x13);
    _bus->sendCommand(0x20);
    _bus->beginWrite();
    _bus->writeC8D8(0x3a, 0x05);
    _bus->endWrite();
    _bus->sendCommand(0x29);
    _bus->beginWrite();
    _bus->writeC8D8(0x53, 0x28);
    _bus->writeC8D8(0x51, 0xd0);
    _bus->writeC8D8(0x58, 0);
    _bus->endWrite();
    delay(10);
  }
};

bool writeReg(uint8_t device, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(device);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readReg(uint8_t device, uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.beginTransmission(device);
  Wire.write(reg);
  if (Wire.endTransmission(false) || Wire.requestFrom(device, count) != count) return false;
  for (int i=0; i<count; ++i) data[i] = Wire.read();
  return true;
}

bool begin() {
  Wire.begin(15,14,400000);
  pinMode(21, INPUT_PULLUP);
  // XCA9554 pins 0..2 reset peripherals. Preserve unrelated outputs.
  uint8_t config, value;
  if (!readReg(0x20,3,&config,1) || !readReg(0x20,1,&value,1) ||
      !writeReg(0x20,1,value & ~7) || !writeReg(0x20,3,config & ~7)) return false;
  delay(25);
  if (!writeReg(0x20,1,value | 7)) return false;
  delay(150);
  for (int i=0; i<12 && !touch; ++i) {
    if (readReg(0x38,2,&value,1)) touch=0x38;
    else if (readReg(0x15,2,&value,1)) touch=0x15;
    else delay(50);
  }
  if (!touch) return false;
  if (touch==0x15) writeReg(touch,0xfe,1); // CST820: keep I2C available
  if (touch==0x38) display = new V1Panel();
  else display = new Arduino_CO5300(&bus,-1,0,false,width,height,16,0,0,0);
  screen = new Arduino_Canvas(width,height,display);
  if (!screen->begin(40000000)) return false;
  display->setBrightness(150);
  return true;
}

// A held finger must never advance from review into purchase.
int press(bool &touched, int &touchX) {
  static int releases = 0;
  uint8_t data[5];
  if (!readReg(touch,2,data,5)) return -1;
  if (!(data[0]&15)) {
    if (releases<5) ++releases;
    return -1;
  }
  touched=true;
  bool ready = releases==5;
  releases=0;
  if (!ready || (data[0]&15)!=1) return -1;
  int x=((data[1]&15)<<8)|data[2], y=((data[3]&15)<<8)|data[4];
  touchX=x;
  return x>=16 && x<352 && y<height ? y : -1;
}

void text(int x, int y, int scale, uint16_t color, const String& s) {
  screen->setTextSize(scale);
  screen->setTextColor(color);
  screen->setCursor(x,y);
  screen->print(s);
}

void paintCountdown() {
  char label[16];
  snprintf(label,sizeof(label),"Next %02u:%02u",unsigned(countdownSeconds/60),unsigned(countdownSeconds%60));
  text(56,27,2,0x8759,label);
}

void tickCountdown(uint32_t seconds) {
  if (!seconds || countdownSeconds==seconds) return;
  countdownSeconds=seconds;
  screen->fillRect(56,27,120,16,0);
  paintCountdown();
  // Transfer only the changed scan lines. Do not call wake() or reset dimming.
  display->draw16bitRGBBitmap(0,26,screen->getFramebuffer()+26*width,width,18);
}

void wake() {
  lastActive=millis();
  if (dimmed) display->setBrightness(150);
  dimmed=false;
}

// A touch that wakes the panel must not also buy an answer.
bool idle(int y) {
  if (y>=0) {
    bool wasDimmed=dimmed;
    wake();
    return wasDimmed;
  }
  if (!dimmed && millis()-lastActive>45000) {
    display->setBrightness(14);
    dimmed=true;
  }
  return false;
}

void draw(const String& title, const String& message, const String& action="",
          const String& note="", bool pay=false, const std::string *poem=nullptr, bool result=false, int replyPage=-1) {
  if (!screen) return;
  wake();
  constexpr uint16_t mint=0x8759, dim=0x9d57, ink=0x0883, amber=0xfd4f;
  screen->fillScreen(0);
  screen->setTextWrap(false);
  screen->fillRoundRect(20,22,24,24,7,mint);
  screen->fillCircle(32,34,5,ink);
  if (hasCountdown()) paintCountdown();
  else text(56,27,2,mint,"SMARTTHING");
  if (standaloneHeader) {
    screen->fillRoundRect(225,10,126,48,14,(refillLink || backLink)?mint:dim);
    text(backLink?264:252,27,2,ink,backLink?"Back":"Top up");
  } else text(246,27,2,dim,"Clear402");
  screen->drawFastHLine(20,63,328,0x21e7);
  text(20,84,3,0xffff,title);
  if (poem) {
    for (int i=0; i<3; ++i) {
      String line=poem[i].c_str();
      int y=154+55*i;
      if (line.length()>27) {
        int cut=line.lastIndexOf(' ',27);
        if (cut<1 || line.length()-cut-1>27) cut=27;
        text((width-12*cut)/2,y-11,2,0xffff,line.substring(0,cut));
        line=line.substring(cut);
        line.trim();
        y+=11;
      }
      text((width-12*int(line.length()))/2,y,2,0xffff,line);
    }
  }
  visibleReply=replyPage<0?ReplyPage("",0,0):ReplyPage(message.c_str(),message.length(),replyPage);
  if (replyPage>=0) {
    const auto &p=visibleReply;
    for (int i=0;i<ReplyPage::rows && p.end[i]>p.start[i];++i)
      text(20,122+21*i,2,0xffff,message.substring(p.start[i],p.end[i]));
    if (p.count>1) {
      screen->fillRoundRect(16,254,112,48,12,0x1125);
      screen->fillRoundRect(240,254,112,48,12,0x1125);
      text(36,270,2,p.number?mint:dim,"< Prev");
      text(260,270,2,p.number+1<p.count?mint:dim,"Next >");
      String label=String(p.number+1)+" / "+String(p.count);
      text((width-12*int(label.length()))/2,270,2,0xffff,label);
    }
  }
  int y=136;
  // The built-in font is 6x8 at scale 1. Wrap to 27 columns.
  int start=0, length=message.length();
  while (replyPage<0 && !poem && start<length && y<=292) {
    int end=min(length,start+27);
    if (end<length && message[end]!=' ') {
      int space=message.lastIndexOf(' ',end);
      if (space>=start+20) end=space;
    }
    text(20,y,2,0xffff,message.substring(start,end));
    start=end;
    while (start<length && message[start]==' ') ++start;
    y+=22;
  }
  if (standaloneHeader && refillLink && breakdown.length()) {
    screen->fillRoundRect(16,309,336,51,12,0x1125);
    text((width-12*int(note.length()))/2,315,2,mint,note);
    text((width-12*int(breakdown.length()))/2,337,2,0xffff,breakdown);
  } else if (result) {
    screen->fillRoundRect(16,311,336,44,12,0x1125);
    text((width-12*int(note.length()))/2,325,2,mint,note);
  } else text(20,329,2,dim,note);
  if (action.length()) {
    screen->fillRoundRect(16,368,336,60,18,pay?amber:mint);
    text((width-12*action.length())/2,391,2,ink,action);
  }
  screen->flush();
}

bool healthy() { return screen!=nullptr; }
const char *displayId() { return touch==0x38?"DISPLAY V1":"DISPLAY V2"; }
const char *readyNote() { return touch==0x38?"V1 / Ready for USB":"V2 / Ready for USB"; }
Input input() {
  bool touched=false;
  int x=0;
  int y=press(touched,x);
  Action action=touchAction(x,y);
  if (action==Action::Other) action=visibleReply.hit(x,y);
  return {action,touched,idle(y)};
}

void blockScreen(const blockmonitor::Block &b,const String &mined,const String &status) {
  wake();
  screen->fillScreen(0);
  screen->setTextWrap(false);
  text(20,27,2,0x8759,"BLOCK MONITOR");
  screen->fillRoundRect(225,10,126,48,14,0x8759);
  text(252,27,2,0x0883,"Top up");
  text(20,80,2,0xfd4f,"BITCOIN");
  if (b.height) {
    text(20,110,5,0xffff,"#"+String(b.height));
    text(20,166,2,0x9d57,mined);
    text(20,206,2,0xffff,String(b.transactions)+" transactions");
    text(20,237,2,0xffff,String(b.bytes)+" bytes");
    text(20,268,2,0xffff,String(b.weight)+" weight units");
    text(20,308,2,0x9d57,"Hash ..."+String(b.suffix));
  } else text(20,130,3,0xffff,"Latest block");
  text(20,359,2,0x8759,status);
  text(20,395,2,0x9d57,"mempool.space / 10 min");
  screen->flush();
}

void drawFunds(int balance,int reserve,size_t count,size_t slots,bool room) {
  draw("Credits","",room?"Receive via Bluetooth":"Back",
       room?"Clear Brazil":"Reserve full");
  text(24,140,2,0xffff,"Active");
  text(255,140,2,0xffff,String(balance));
  text(24,179,2,0xffff,"Reserve");
  text(255,179,2,0xffff,String(reserve));
  screen->drawFastHLine(24,211,320,0x21e7);
  text(24,226,3,0x8759,"Total");
  text(255,226,3,0x8759,String(balance+reserve));
  text(24,275,2,0x9d57,String(count)+" / "+
              String(slots)+" reserve tokens");
  screen->flush();
}

void drawPairing(const String& code) {
  draw("Top up","Compare all 16 characters with OakGate before sending.","Cancel","Expires in 2 minutes");
  text(40,248,3,0xffff,code);
  screen->flush();
}

void drawReceipt(int amount,const String& code) {
  draw("Check receipt",String(amount)+" Inference Credits. Match the receipt on your phone.","Accept credits","Tap above to cancel");
  text(112,248,3,0xffff,code);
  screen->flush();
}
}
