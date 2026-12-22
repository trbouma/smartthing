#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include "trust.h"
#include "contract.h"

namespace gateway {
constexpr char base[] = "https://compute.safebox.dev";
constexpr char chat[] = "/v1/chat/completions?route=inference-mistral";
constexpr char terms[] = "/api/terms?route=inference-mistral";

bool connect() {
  if (WiFi.status()!=WL_CONNECTED) WiFi.reconnect();
  for (int i=0; i<80 && WiFi.status()!=WL_CONNECTED; ++i) delay(200);
  if (WiFi.status()!=WL_CONNECTED) return false;
  if (time(nullptr)<1767225600) {
    configTime(0,0,"time.cloudflare.com","pool.ntp.org");
    for (int i=0; i<60 && time(nullptr)<1767225600; ++i) delay(200);
  }
  return time(nullptr)>=1767225600;
}

// Only call fixed HTTPS routes. No redirects, tracing or insecure TLS fallback.
int request(const char *path, const String& body, JsonDocument& out,
            const char *token=nullptr, const char *ticket=nullptr) {
  WiFiClientSecure tls;
  tls.setCACert(rootCA);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(12000);
  http.setTimeout(55000);
  http.useHTTP10(true);
  if (!http.begin(tls,String(base)+path)) return -1;
  const char *headers[] = {"X-Cashu"};
  http.collectHeaders(headers,1);
  if (token) http.addHeader("X-Cashu",token);
  if (ticket) http.addHeader("X-Clear402-Ticket",ticket);
  if (body.length()) http.addHeader("Content-Type","application/json");
  int status=body.length()?http.POST(body):http.GET();
  if (status==402 && http.header("X-Cashu")!=contract::challenge) status=-2;
  if (status==200) {
    if (http.getSize()>32768 || deserializeJson(out,http.getStream()) || out.overflowed()) status=-3;
  }
  http.end();
  return status;
}

bool quote(const String& body, bool &early) {
  JsonDocument t;
  if (request(terms,"",t)!=200 || !contract::matches(t.as<JsonVariantConst>())) return false;
  early=t["early_reply"].as<bool>();
  t.clear();
  return request(chat,body,t)==402;
}
}
