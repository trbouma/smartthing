#pragma once
#include "gateway.h"

// Funding requests use JSON, not the inference X-Cashu header. Never
// follow a redirect or take a network destination from a token or offer.
namespace funding {
inline bool call(const String &path,JsonDocument &reply,const JsonDocument *payload=nullptr,
                 const char *retry=nullptr,const char *credential=nullptr) {
  if (!path.startsWith("/v1/funding/") && path!="/info") return false;
  if ((retry && !contract::hexKey(retry)) ||
      (credential && !contract::hexKey(credential)) || !gateway::connect()) return false;
  WiFiClientSecure tls;
  tls.setCACert(rootCA);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.useHTTP10(true);
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  if (!http.begin(tls,String(gateway::base)+path)) return false;
  if (credential) http.addHeader("Authorization",String("Bearer ")+credential);
  if (retry) http.addHeader("Idempotency-Key",retry);
  String body;
  if (payload) {
    if (payload->overflowed() || serializeJson(*payload,body)!=measureJson(*payload)) return false;
    http.addHeader("Content-Type","application/json");
  }
  int status=payload?http.POST(body):http.GET();
  bool ok=status==200 && http.getSize()>0 && http.getSize()<=32768 &&
          !deserializeJson(reply,http.getStream()) && !reply.overflowed();
  http.end();
  return ok;
}
}
