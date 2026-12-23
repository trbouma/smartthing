#pragma once

namespace panel {
// Four lines of proportional type. Keep only the requested page's byte ranges.
struct PaperPage {
  static constexpr int rows=4, width=628;
  int start[rows]={}, end[rows]={}, used=0, count=1;
  template<class Advance>
  PaperPage(const char *text,int page,Advance advance) {
    int pos=0, lines=0;
    while (text[pos]) {
      while (text[pos]==' ') ++pos;
      if (!text[pos]) break;
      int cut=pos, space=pos, pixels=0;
      while (text[cut]) {
        if (text[cut]==' ') space=cut;
        pixels+=advance(text[cut]);
        if (pixels>width) break;
        ++cut;
      }
      if (text[cut] && space>pos) cut=space;
      if (cut==pos) ++cut;
      if (lines/rows==page) {
        start[used]=pos;
        end[used++]=cut;
      }
      ++lines;
      pos=cut;
    }
    if (lines) count=(lines+rows-1)/rows;
  }
  static bool canMove(int page,int count,int delta) {
    return page+delta>=0 && page+delta<count;
  }
};
}
