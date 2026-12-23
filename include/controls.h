#pragma once
#include <stdint.h>

namespace panel {
enum class Action { None, Primary, Header, Back, Other, Previous, Next };
struct Input { Action action; bool touched; bool wakeOnly; };

// 368 x 448 AMOLED, 27 characters per line. Keep the bottom action separate.
struct ReplyPage {
  static constexpr int rows=6, columns=27;
  int start[rows]={}, end[rows]={};
  int number=0, count=1;

  ReplyPage(const char *text,int length,int requested) {
    int pos=0, lines=0;
    while (pos<length) {
      while (pos<length && text[pos]==' ') ++pos;
      if (pos==length) break;
      int cut=pos+columns;
      if (cut>=length) cut=length;
      else if (text[cut]!=' ') {
        int space=cut;
        while (space>pos && text[space]!=' ') --space;
        if (space>pos) cut=space; // Split only words longer than a whole line.
      }
      int current=lines/rows;
      if (current==requested) {
        start[lines%rows]=pos;
        end[lines%rows]=cut;
      }
      ++lines;
      pos=cut;
    }
    count=lines ? (lines+rows-1)/rows : 1;
    number=requested;
  }
  Action hit(int x,int y) const {
    if (count>1 && y>=254 && y<302) {
      if (number>0 && x>=16 && x<128) return Action::Previous;
      if (number+1<count && x>=240 && x<352) return Action::Next;
    }
    return Action::Other;
  }
};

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
