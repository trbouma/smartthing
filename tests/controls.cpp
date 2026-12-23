#include "controls.h"
#include "chat_page.h"
#include <cassert>
#include <string>
using namespace panel;

int main() {
  assert(touchAction(250,-1)==Action::None);
  assert(touchAction(224,10)==Action::Other);
  assert(touchAction(225,10)==Action::Header);
  assert(touchAction(351,58)==Action::Header);
  assert(touchAction(250,59)==Action::Other);
  assert(touchAction(200,367)==Action::Other);
  assert(touchAction(200,368)==Action::Primary);
  assert(touchAction(200,428)==Action::Primary);
  assert(touchAction(200,429)==Action::Other);
  // A six-line page leaves room for the pager, credit strip and pause button.
  std::string longWord(ReplyPage::columns*ReplyPage::rows,'a');
  ReplyPage single(longWord.c_str(),longWord.size(),0);
  assert(single.count==1 && single.hit(300,280)==Action::Other);
  longWord+=longWord+"Z";
  ReplyPage first(longWord.c_str(),longWord.size(),0);
  ReplyPage middle(longWord.c_str(),longWord.size(),1);
  ReplyPage last(longWord.c_str(),longWord.size(),2);
  assert(first.count==3 && first.hit(16,254)==Action::Other);
  assert(first.hit(240,254)==Action::Next && first.hit(351,301)==Action::Next);
  assert(middle.hit(127,301)==Action::Previous && middle.hit(300,270)==Action::Next);
  assert(middle.hit(128,270)==Action::Other && middle.hit(300,302)==Action::Other);
  assert(last.hit(16,254)==Action::Previous && last.hit(300,280)==Action::Other);
  assert(last.end[0]-last.start[0]==1 && longWord[last.start[0]]=='Z');
  assert(last.hit(180,390)==Action::Other && touchAction(180,390)==Action::Primary);
  std::string sentence;
  for (int i=0;i<80;i++) sentence+="Every word belongs here. ";
  sentence.pop_back(); // Replies are trimmed before display.
  std::string rebuilt;
  for (int i=0;;++i) {
    ReplyPage part(sentence.c_str(),sentence.size(),i);
    for (int j=0;j<ReplyPage::rows && part.end[j]>part.start[j];++j) {
      int size=part.end[j]-part.start[j];
      assert(size<=27);
      if (!rebuilt.empty()) rebuilt+=" ";
      rebuilt+=sentence.substr(part.start[j],size);
    }
    if (i+1==part.count) break;
  }
  assert(rebuilt==sentence);
  // CrowPanel measures glyphs in pixels and ignores wheel movement at either edge.
  auto advance=[](char c){return c=='W'?30:10;};
  assert(!PaperPage::canMove(0,1,-1) && !PaperPage::canMove(0,1,1));
  assert(PaperPage::canMove(0,2,1) && PaperPage::canMove(1,2,-1));
  assert(!PaperPage::canMove(1,2,1));
  assert(PaperPage("",0,advance).count==1);
  std::string wide(81,'W');
  PaperPage full(wide.c_str(),0,advance), tail(wide.c_str(),1,advance);
  assert(full.count==2 && full.used==4 && full.end[3]==80);
  assert(tail.used==1 && tail.start[0]==80 && tail.end[0]==81);
  rebuilt.clear();
  for (int i=0;;++i) {
    PaperPage part(sentence.c_str(),i,advance);
    for (int j=0;j<part.used;++j) {
      int size=part.end[j]-part.start[j];
      assert(size*10<=PaperPage::width);
      if (!rebuilt.empty()) rebuilt+=" ";
      rebuilt+=sentence.substr(part.start[j],size);
    }
    if (i+1==part.count) break;
  }
  assert(rebuilt==sentence);
  Buttons b;
  assert(b.sample(0,Ok)==Action::None);
  assert(b.sample(1000,Ok)==Action::None);
  auto press=[&](unsigned key, Action action) {
    static uint32_t now=2000;
    assert(b.sample(now,0)==Action::None);
    assert(b.sample(now+50,0)==Action::None);
    assert(b.sample(now+60,key)==Action::None);
    assert(b.sample(now+84,key)==Action::None);
    assert(b.sample(now+85,key)==action);
    assert(b.sample(now+500,key)==Action::None);
    assert(b.sample(now+520,0)==Action::None);
    assert(b.sample(now+530,key)==Action::None);
    assert(b.sample(now+650,key)==Action::None);
    now+=1000;
  };
  press(Ok,Action::Primary);
  press(Menu,Action::Header);
  press(Exit,Action::Back);
  press(Prev,Action::Previous);
  press(Next,Action::Next);
  press(Ok|Next,Action::None);
  assert(b.sample(8100,Ok)==Action::None);
  assert(b.sample(8200,Ok)==Action::None);
  b=Buttons{};
  assert(b.sample(UINT32_MAX-60,0)==Action::None);
  assert(b.sample(UINT32_MAX-5,0)==Action::None);
  assert(b.sample(UINT32_MAX-2,Ok)==Action::None);
  assert(b.sample(25,Ok)==Action::Primary);
}
