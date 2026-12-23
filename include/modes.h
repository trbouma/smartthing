#pragma once
#include <string>

namespace modes {
// Existing Why purchases must serialize to exactly the same request on retry.
inline std::string prompt(bool haiku, const std::string &seed) {
  if (!haiku) return seed+" Answer briefly in plain ASCII, under 160 characters.";
  return "Write a new English haiku. Carry one image from the seed into a new scene. "
         "Only 3 lines, 5/7/5 syllables, max 27 ASCII characters per line. No title. Seed: "+seed;
}

inline std::string nextPoem(const std::string &answer) {
  std::string seed=answer.substr(0,320);
  for (char &c:seed) if (c=='\n') c=' ';
  return seed;
}

// Keep the original answer for recovery. Only the display copy is trimmed.
inline bool verses(const std::string &answer, std::string (&lines)[3]) {
  size_t start=0;
  int count=0;
  while (start<answer.size()) {
    size_t end=answer.find('\n',start);
    auto line=answer.substr(start,end-start);
    size_t first=line.find_first_not_of(" \r\t");
    if (first!=std::string::npos) {
      if (count==3) return false;
      line=line.substr(first,line.find_last_not_of(" \r\t")-first+1);
      if (line.size()>54) return false;
      lines[count++]=line;
    }
    if (end==std::string::npos) break;
    start=end+1;
  }
  return count==3;
}
}

#include <cstdint>
namespace modes {
inline std::string triviaPrompt(const std::string &topic) {
  return "Give one surprising, well-established trivia fact about "+topic+
    ". Choose an unusual example. Plain ASCII, at most 120 characters. No title, question or preamble.";
}

inline const char *topic(uint32_t random, const std::string &previous) {
  static const char *const topics[]={
    "volcanoes","ancient inventions","deep sea life","the Moon","languages",
    "birds","the history of food","musical instruments","unusual plants",
    "early computers","glaciers","architecture","the solar system","maps",
    "insects","shipwrecks","everyday physics","lost cities","animal senses",
    "weather","mathematics","dinosaurs","optical illusions","ocean currents"
  };
  constexpr size_t count=sizeof(topics)/sizeof(*topics);
  size_t i=random%count;
  return previous==topics[i]?topics[(i+1)%count]:topics[i];
}

template<uint32_t interval>
struct Schedule {
  uint32_t last=0;
  void start(uint32_t now) { last=now; }
  // Start the next interval before network I/O.
  // An offer check or recovery of an existing purchase is not a new fact.
  void onRequest(uint32_t now, bool paid, bool retry) {
    if (paid && !retry) last=now;
  }
  uint32_t secondsLeft(uint32_t now) const {
    const uint32_t elapsed=now-last;
    return elapsed>=interval ? 0 : (interval-elapsed+999)/1000;
  }
  bool due(uint32_t now, bool enabled, int balance, bool ready) const {
    return enabled && balance>0 && ready && secondsLeft(now)==0;
  }
};

using TriviaSchedule=Schedule<3600000>;
constexpr uint32_t chatSeconds=10*60;
using ChatSchedule=Schedule<chatSeconds*1000>;

// The opening topic and the last settled line are enough to reconstruct a retry.
// 0 opens as Pip, 1 replies as Kit, 2 replies as Pip.
struct Conversation {
  std::string topic;
  int turn=0;
  bool paused=false;
  ChatSchedule timer;
  bool awaitingDisplay=true;
  bool due(uint32_t now, int balance) const {
    return timer.due(now,!paused,balance,!awaitingDisplay);
  }
  void toggle() {
    paused=!paused;
    awaitingDisplay=true;
  }
  void beginTurn() { awaitingDisplay=true; }
  void advance() { turn=turn==1?2:1; }
  void displayed(uint32_t now) {
    // Start after the first complete frame. Paging and redraws keep the deadline.
    if (awaitingDisplay && !paused) {
      timer.start(now);
      awaitingDisplay=false;
    }
  }
  const char *lastSpeaker() const { return turn==1?"Pip":"Kit"; }
  std::string prompt(const std::string &line) const {
    std::string text="Two friends are chatting. ";
    text+=turn==1?"You are Kit, practical and witty. ":"You are Pip, curious and imaginative. ";
    text+="Write only your next spoken line in plain ASCII, under 115 characters, without a name or label. "
          "Add one new thought. Topic: "+topic;
    if (turn) text+="\nRespond directly to "+std::string(lastSpeaker())+": "+line;
    else text+="\nOpen the conversation with a question for Kit.";
    return text;
  }
};
}
