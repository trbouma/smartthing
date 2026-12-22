#pragma once
#include <stdint.h>

namespace panel {
enum class Action { None, Primary, Header, Back, Other, Previous, Next };
struct Input { Action action; bool touched; bool wakeOnly; };

inline Action touchAction(int x,int y) {
  if (y<0) return Action::None;
  if (x>=225 && y>=10 && y<=58) return Action::Header;
  if (y>=368 && y<=428) return Action::Primary;
  return Action::Other;
}

enum Key : unsigned { Ok=1, Menu=2, Exit=4, Prev=8, Next=16 };
class Buttons {
  unsigned last=~0u;
  uint32_t changed=0;
  bool armed=false;
 public:
  // Require a stable release at boot, after redraws and between actions.
  Action sample(uint32_t now,unsigned keys) {
    if (keys!=last) {
      if (last && keys) armed=false;
      changed=now;
      last=keys;
    }
    if (!keys) {
      if (now-changed>=50) armed=true;
      return Action::None;
    }
    if (!armed || now-changed<25) return Action::None;
    armed=false;
    switch (keys) {
      case Ok: return Action::Primary;
      case Menu: return Action::Header;
      case Exit: return Action::Back;
      case Prev: return Action::Previous;
      case Next: return Action::Next;
      default: return Action::None;
    }
  }
};
}
