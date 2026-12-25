#pragma once
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "block_trust.h"
#include "blockmonitor.h"

namespace blockmonitor {
// Dedicated public GET. No access to the payment session, headers or tokens.
template<class Parser>
inline bool fetchPublic(const char *url,Parser decode) {
  WiFiClientSecure tls;
  tls.setCACert(blockCA);
  tls.setHandshakeTimeout(8);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(6000);
  http.setTimeout(6000);
  http.useHTTP10(true);
  if (!http.begin(tls,url)) return false;
  int code=http.GET(), size=http.getSize();
  bool ok=false;
  if (code==200 && size>0 && size<=8192) {
    String data=http.getString();
    ok=data.length()==size && decode(data.c_str(),data.length());
  }
  http.end();
  return ok;
}

inline bool fetch(Block &block) {
  return fetchPublic("https://mempool.space/api/blocks",[&](const char *data,size_t length) {
    return parse(data,length,block);
  });
}

inline bool fetchUsd(char (&quote)[24]) {
  quote[0]=0;
  return fetchPublic("https://mempool.space/api/v1/prices",[&](const char *data,size_t length) {
    return usdQuote(data,length,quote);
  });
}
}
