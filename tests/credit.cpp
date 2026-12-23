#include "credit.h"
#include <cassert>
#include <iostream>
#include <vector>

// Test the same reader used on the ESP against real CBOR wire encodings.
int main() {
  int expected;
  std::string hex;
  unsigned tested=0;
  while (std::cin >> expected >> hex) {
    std::vector<uint8_t> data;
    for (size_t i=0;i<hex.size();i+=2) data.push_back(std::stoi(hex.substr(i,2),nullptr,16));
    auto valid=[&](size_t len,unsigned n) {
      credit::Reader reader{data.data(),data.data()+len};
      return reader.validate(n);
    };
    if (expected>0) {
      assert(valid(data.size(),expected));
      std::set<std::string> held;
      credit::Reader first{data.data(),data.data()+data.size()},second=first;
      assert(first.validate(expected,&held));
      assert(!second.validate(expected,&held));
      assert(!valid(data.size(),expected+1));
      for (size_t n=0;n<data.size();n++) assert(!valid(n,expected));
    } else assert(!valid(data.size(),-expected));
    ++tested;
  }
  assert(tested>=1010);
  std::cout<<tested<<" token cases passed\n";
}
