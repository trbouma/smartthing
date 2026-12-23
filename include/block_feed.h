#pragma once
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "block_trust.h"
#include "blockmonitor.h"

namespace blockmonitor {
// Dedicated public GET. No access to the payment session, headers or tokens.
inline bool fetch(Block &block) {
  WiFiClientSecure tls;
  tls.setCACert(blockCA);
  tls.setHandshakeTimeout(8);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(6000);
  http.setTimeout(6000);
  http.useHTTP10(true);
  if (!http.begin(tls,"https://mempool.space/api/blocks")) return false;
  int code=http.GET(), size=http.getSize();
  bool ok=false;
  if (code==200 && size>0 && size<=8192) {
    String data=http.getString();
    ok=data.length()==size && parse(data.c_str(),data.length(),block);
  }
  http.end();
  return ok;
}
}
