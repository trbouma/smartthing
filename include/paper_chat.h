#pragma once
#include "chat_page.h"
#include <Fonts/FreeSerif18pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

namespace panel {
int paperPages=1;
String floatLabel;

void chatLabel(int x,int baseline,const GFXfont &font,const String &text,
               bool centered=false,bool inverted=false) {
  epd.setFont(&font);
  epd.setTextSize(1);
  epd.setTextColor(inverted?GxEPD_WHITE:GxEPD_BLACK);
  if (centered) {
    int16_t left,top;
    uint16_t w,h;
    epd.getTextBounds(text,0,0,&left,&top,&w,&h);
    x-=left+w/2;
  }
  epd.setCursor(x,baseline);
  epd.print(text);
  epd.setFont(nullptr); // Keep the standard font for countdown ticks and other screens.
}

void portrait(const String &speaker) {
  // Each square is four physical pixels. Pip has an aerial, Kit has pointed ears.
  static const char *pip[]={
    "        ##        ","        ##        ","        #         ",
    "  ##############  "," ################ "," ##            ## ",
    "###   ##  ##   ###","###   ##  ##   ###","###            ###",
    " ##  #      #  ## "," ##   ######   ## "," ################ ",
    "  ##############  ","     ##    ##     "};
  static const char *kit[]={
    " ##            ## "," ###          ### "," ####        #### ",
    " ################ "," ################ "," ##            ## ",
    " ##  ##    ##  ## "," ## #  #  #  # ## "," ##            ## ",
    " ##     ##     ## "," ##    #  #    ## "," ################ ",
    "  ##############  ","     ##    ##     "};
  if (speaker=="Pip" || speaker=="Kit") {
    for (int y=0;y<14;++y)
      for (int x=0;x<18;++x)
        if ((speaker=="Pip"?pip:kit)[y][x]=='#')
          epd.fillRect(32+x*4,82+y*4,4,4,GxEPD_BLACK);
    chatLabel(68,171,FreeSansBold12pt7b,speaker,true);
  } else chatLabel(68,138,FreeSansBold9pt7b,speaker,true);
}

void paperChat(const String &speaker,const String &text,int &page,const String &action,
               const String &credits,bool paused,bool funded) {
  auto advance=[](unsigned char c) {
    return FreeSerif18pt7b.glyph[(c>=32 && c<=126?c:32)-32].xAdvance;
  };
  PaperPage lines(text.c_str(),page,advance);
  paperPages=lines.count;
  if (page<0 || page>=paperPages) {
    page=0;
    lines=PaperPage(text.c_str(),page,advance);
  }
  epd.fillScreen(GxEPD_WHITE);
  if (hasCountdown()) paintCountdown();
  else label(18,15,2,!funded?"Empty":paused?"Paused":"Ready");
  if (floatLabel.length()) {
    chatLabel(287,30,FreeSansBold9pt7b,"CHATTERBOX",true);
    chatLabel(500,30,FreeSansBold9pt7b,floatLabel,true);
  } else chatLabel(396,31,FreeSansBold12pt7b,"CHATTERBOX",true);
  chatLabel(708,29,FreeSansBold9pt7b,"MENU  Top up",true);
  epd.drawFastHLine(18,45,756,GxEPD_BLACK);
  portrait(speaker);
  for (int i=0;i<lines.used;++i)
    chatLabel(142,141+(2*i+1-lines.used)*19,FreeSerif18pt7b,
              text.substring(lines.start[i],lines.end[i]));
  epd.drawFastHLine(18,217,756,GxEPD_BLACK);
  chatLabel(18,239,FreeSansBold9pt7b,credits);
  chatLabel(18,261,FreeSansBold9pt7b,breakdown);
  if (paperPages>1) {
    String indicator=String(page+1)+" / "+String(paperPages);
    chatLabel(445,250,FreeSansBold9pt7b,"Wheel   "+indicator,true);
    if (page>0) epd.fillTriangle(353,244,362,237,362,251,GxEPD_BLACK);
    if (page+1<paperPages) epd.fillTriangle(537,244,528,237,528,251,GxEPD_BLACK);
  }
  epd.fillRect(613,226,161,38,GxEPD_BLACK);
  chatLabel(693,251,FreeSansBold9pt7b,"OK   "+action,true,true);
  present();
}
}
