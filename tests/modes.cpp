#include "modes.h"
#include <cassert>

int main() {
  modes::Conversation chat;
  chat.topic="Could cats run a city?";
  assert(!chat.due(900000,3));
  chat.displayed(100);
  assert(chat.timer.secondsLeft(100)==600);
  assert(!chat.due(60100,3)); // Old one-minute deadline.
  assert(!chat.timer.due(600099,true,3,true));
  assert(chat.timer.due(600100,true,3,true));
  assert(!chat.timer.due(600100,true,0,true));
  assert(!chat.timer.due(600100,false,3,true));
  assert(!chat.timer.due(600100,true,3,false));
  const auto first=chat.prompt(chat.topic);
  assert(first.find(chat.topic)!=std::string::npos && first.find("You are Pip")!=std::string::npos);
  chat.beginTurn();
  assert(chat.prompt(chat.topic)==first);
  chat.advance();
  assert(!chat.due(605100,3)); // Response received, frame still being drawn.
  chat.displayed(605200);
  assert(chat.timer.secondsLeft(605200)==600);
  chat.displayed(900000); // Paging must not restart the countdown.
  assert(!chat.due(1205199,3));
  assert(chat.due(1205200,3));
  const auto second=chat.prompt("Who would be mayor?");
  assert(second.find("You are Kit")!=std::string::npos && second.find(chat.topic)!=std::string::npos);
  assert(second.find("Pip: Who would be mayor?")!=std::string::npos);
  modes::Conversation restored;
  restored.topic=chat.topic;
  restored.turn=chat.turn;
  assert(restored.prompt("Who would be mayor?")==second);
  chat.beginTurn();
  assert(!chat.due(1930000,1)); // No second request during a slow turn.
  chat.advance();
  chat.displayed(1930500);
  assert(chat.timer.secondsLeft(1930500)==600);
  assert(!chat.due(2530499,1) && chat.due(2530500,1));
  assert(!chat.due(2530500,0));
  assert(chat.prompt("The tabby.").find("Kit: The tabby.")!=std::string::npos);
  assert(chat.prompt("The tabby.").find("You are Pip")!=std::string::npos);
  chat.timer.start(UINT32_MAX-20000);
  assert(!chat.timer.due(579998,true,1,true));
  assert(chat.timer.due(579999,true,1,true));

  chat.toggle();
  chat.displayed(100000);
  assert(chat.paused && !chat.due(1000000,10));
  chat.toggle();
  chat.displayed(1000000);
  assert(!chat.paused && !chat.due(1599999,10));
  // A finite three-credit allowance buys exactly three turns.
  int credits=3, turns=0;
  for (uint32_t now=1000000; now<4000000; now+=1000) {
    if (!chat.due(now,credits)) continue;
    chat.beginTurn();
    chat.advance();
    chat.displayed(now+5000);
    --credits;
    ++turns;
    now+=5000;
  }
  assert(turns==3 && credits==0 && !chat.due(4500000,0));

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
