#include "controls.h"
#include <cassert>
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
