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

struct TriviaSchedule {
  static constexpr uint32_t interval=3600000;
  uint32_t last=0;
  void start(uint32_t now) { last=now; }
  // Both scheduled and manual requests start the next hour before network I/O.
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
}
