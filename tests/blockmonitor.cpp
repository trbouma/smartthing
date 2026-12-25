#include "blockmonitor.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <string>
using namespace blockmonitor;

int main(int argc,char **argv) {
  char quote[24];
  auto ticker=[&](const std::string &json){return usdQuote(json.data(),json.size(),quote);};
  assert(ticker(R"({"time":1798233005,"USD":49448,"EUR":46282})"));
  assert(std::string(quote)=="$49,448 USD");
  assert(ticker(R"({"USD":1000001})"));
  assert(std::string(quote)=="$1,000,001 USD");
  for (auto bad:{"{}",R"({"USD":"99"})",R"({"USD":-1})",R"({"USD":0})",R"({"EUR":22})","null","{"})
    assert(!ticker(bad) && !*quote);
  Schedule timer;
  uint32_t start=0xffff0000u;
  assert(timer.due(start));
  timer.mark(start);
  assert(!timer.due(start+599999));
  assert(timer.due(start+600000));
  timer.mark(start+600000);
  assert(!timer.due(start+600001));

  Block b;
  const std::string good=R"([{"id":"00000000000000000001fa818509aa8ba5721f635fccd2fd67716f3148a0fe60","height":981248,"timestamp":1797985127,"tx_count":9040,"size":1220343,"weight":3993762},{"height":981247}])";
  auto read=[&](const std::string &s) { return parse(s.data(),s.size(),b); };
  assert(read(good));
  assert(b.height==981248 && b.timestamp==1797985127 && b.transactions==9040);
  assert(b.bytes==1220343 && b.weight==3993762 && std::string(b.suffix)=="6f3148a0fe60");
  for (auto bad:{"[]","{}","null","[{}]","<html>","[123]"}) assert(!read(bad));
  assert(!read(good.substr(0,good.size()-1)));
  assert(!read(std::string(8193,' ')));
  for (auto key:{"981248","9040","1797985127","1220343","3993762"}) {
    std::string bad=good;
    bad.replace(bad.find(key),strlen(key),"-1");
    assert(!read(bad));
  }
  std::string bad=good;
  bad.replace(bad.find("3993762"),7,"4000001");
  assert(!read(bad));
  bad=good;
  bad[bad.find("fe60")]='X';
  assert(!read(bad));
  assert(b.height==981248 && b.transactions==9040 && b.weight==3993762);
  if (argc==2) {
    std::ifstream input(argv[1]);
    std::string json((std::istreambuf_iterator<char>(input)),{});
    assert(read(json));
    std::cout<<"Parsed public block "<<b.height<<" with "<<b.transactions<<" transactions\n";
  }
}
