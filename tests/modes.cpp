#include "modes.h"
#include <cassert>

int main() {
  modes::TriviaSchedule timer;
  constexpr uint32_t hour=3600000;
  timer.start(0);
  assert(timer.secondsLeft(0)==3600);
  assert(timer.secondsLeft(999)==3600);
  assert(timer.secondsLeft(1000)==3599);
  assert(timer.secondsLeft(hour-1)==1);
  assert(timer.secondsLeft(hour)==0);
  assert(timer.secondsLeft(hour+5000)==0);
  // A free offer check at minute 55 does not postpone the scheduled purchase.
  timer.onRequest(55*60000,false,false);
  assert(timer.secondsLeft(55*60000)==300);
  assert(!timer.due(hour-1,true,2,true));
  assert(!timer.due(hour,false,2,true));
  assert(!timer.due(hour,true,0,true));
  assert(!timer.due(hour,true,2,false));
  assert(timer.due(hour,true,2,true));
  timer.onRequest(hour,true,false);
  // The interval is consumed even if the automatic quote fails.
  assert(!timer.due(hour,true,2,true));
  assert(!timer.due(2*hour-1,true,2,true));
  // Requesting a fact one second before the deadline moves it a full hour.
  timer.onRequest(2*hour-1000,true,false);
  assert(timer.secondsLeft(2*hour-1000)==3600);
  assert(!timer.due(2*hour,true,2,true));
  timer.onRequest(2*hour+500,true,true);
  assert(!timer.due(3*hour-1001,true,2,true));
  assert(timer.due(3*hour-1000,true,2,true));
  // A blocked purchase can resume later, with no burst of catch-up purchases.
  assert(timer.due(5*hour,true,1,true));
  timer.onRequest(5*hour,true,false);
  assert(!timer.due(5*hour,true,1,true));
  timer.start(UINT32_MAX-99);
  assert(timer.secondsLeft(900)==3599);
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
