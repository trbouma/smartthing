#include "refill.h"
#include <cassert>
int main() {
  using namespace refill;
  assert(available(true,true,0));
  assert(!available(true,false,0) && !available(false,true,0) && !available(true,true,1));
  Frame a;
  a.append(std::string("\x01\x01",2));
  for (int i=0;i<12;i++) a.append(std::string(20,'x'));
  assert(!a.complete());
  a.append(std::string(17,'y'));
  assert(a.complete());
  a.append("late");
  assert(a.bytes.size()==257);
  for (std::string header:{"x","zz","abc"}) {
    Frame b;
    b.append(header);
    assert(b.invalid);
  }
  Frame c;
  c.append(std::string("\x00\x80",2));
  c.append(std::string(129,'x'));
  assert(c.invalid && !c.complete());
}
