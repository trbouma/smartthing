#pragma once
#include <Fonts/FreeSansBold24pt7b.h>
#include "blockmonitor.h"

namespace mixblock {
constexpr uint16_t ink=0, paper=0xffff;
inline void draw(Adafruit_GFX &screen,const blockmonitor::Block &block,
                 const char *mined,const char *status,const char *quote,const char *next,
                 const char *credits,const char *notice,bool funded) {
  screen.fillScreen(paper);
  screen.setTextWrap(false);
  auto text=[&](int x,int y,const char *s,int scale=2,uint16_t color=ink) {
    screen.setTextColor(color);
    screen.setTextSize(scale);
    screen.setCursor(x,y);
    screen.print(s);
  };
  screen.setFont(nullptr);
  text(10,6,"BITCOIN",3);
  const char *price=*quote?quote:"USD unavailable";
  text(350-9*int(strlen(price)),6,price,3);
  text(566,6,"BLOCK HEIGHT",3);

  if (block.height) {
    char digits[11];
    int n=snprintf(digits,sizeof digits,"%u",unsigned(block.height));
    // Seven windows, with the Bitcoin mark yielding to the millionth block.
    int slots=n>7?n:7;
    int pitch=784/slots;
    int start=(792-pitch*slots)/2+4;
    screen.setFont(&FreeSansBold24pt7b);
    for (int i=0;i<slots;i++) {
      int x=start+i*pitch, width=pitch-8;
      bool symbol=i==0 && n<7;
      screen.fillRoundRect(x,37,width,130,8,ink);
      if (!symbol) screen.fillRoundRect(x+3,40,width-6,124,5,paper);
      if (!symbol && i<slots-n) continue;
      char glyph[]={symbol?'B':digits[i-(slots-n)],0};
      int scale=symbol || slots>7?2:3;
      screen.setTextSize(scale);
      int16_t left,top;
      uint16_t w,h;
      screen.getTextBounds(glyph,0,0,&left,&top,&w,&h);
      text(x+(width-w)/2-left,102-h/2-top,glyph,scale,symbol?paper:ink);
      if (symbol) {
        for (int dx:{-12,4}) {
          screen.fillRect(x+width/2+dx,55,6,14,paper);
          screen.fillRect(x+width/2+dx,135,6,14,paper);
        }
      }
    }
    screen.setFont(nullptr);
    char stats[80];
    snprintf(stats,sizeof stats,"%u TX     %.2f MB     %.2f MWU     %s",
             unsigned(block.transactions),block.bytes/1e6,block.weight/1e6,mined);
    text(396-6*int(strlen(stats)),181,stats);
  } else {
    text(180,92,"Block height unavailable",3);
  }
  screen.drawFastHLine(10,208,772,ink);
  text(10,219,*notice?notice:next);
  if (!*notice) text(782-12*int(strlen(status)),219,status);
  text(10,245,credits);
  text(636,245,"MENU  Top up");
  text(264,245,funded?"OK  Brief Now - 1 credit":"OK  Check offer");
}
}
