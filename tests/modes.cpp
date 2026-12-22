#include "modes.h"
#include <cassert>

int main() {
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
