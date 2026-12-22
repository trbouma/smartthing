#include "modes.h"
#include <cassert>

int main() {
  modes::IdleRefresh timer;
  constexpr uint32_t hour=3600000;
  assert(!timer.due(hour-1,true,2,true));
  assert(!timer.due(hour,false,2,true));
  assert(!timer.due(hour,true,0,true));
  assert(!timer.due(hour,true,2,false));
  assert(timer.due(hour,true,2,true));
  assert(!timer.due(hour+1,true,2,true));
  timer.reset(hour+500);
  assert(!timer.due(2*hour,true,2,true));
  assert(timer.due(5*hour,true,1,true));
  assert(!timer.due(5*hour,true,1,true));
  timer.reset(UINT32_MAX-99);
  assert(!timer.due(hour-101,true,1,true));
  assert(timer.due(hour-100,true,1,true));
  std::string previous=modes::topic(0,"");
  assert(modes::topic(0,previous)!=previous);
  assert(modes::triviaPrompt(previous).find(previous)!=std::string::npos);
  assert(modes::prompt(false,"Why?")=="Why? Answer briefly in plain ASCII, under 160 characters.");
  std::string lines[3];
  std::string poem="A pond\nA frog jumps in\nMorning";
  assert(modes::verses(poem,lines) && lines[1]=="A frog jumps in");
  assert(modes::nextPoem(poem)=="A pond A frog jumps in Morning");
  assert(modes::prompt(true,modes::nextPoem(poem)).find("Seed: A pond A frog jumps in Morning")!=std::string::npos);
  assert(modes::prompt(true,modes::nextPoem(std::string(800,'x'))).size()<=500);
  assert(!modes::verses(poem+"\nTitle",lines));
  assert(!modes::verses("A single line",lines));
  assert(!modes::verses(std::string(55,'x')+"\nb\nc",lines));
}
