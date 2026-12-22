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
