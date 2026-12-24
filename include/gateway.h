#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include "trust.h"
#include "tender.h"
#include "daily.h"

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
            const char *token=nullptr, const char *ticket=nullptr,
            const char *key=nullptr, const char *quote=nullptr) {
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
  if (token) {
    if (!contract::hexKey(key)) return -4;
    http.addHeader("X-Cashu",token);
    http.addHeader("Idempotency-Key",key);
    if (quote && *quote) http.addHeader("X-Clear402-Change",quote);
  }
  if (ticket) http.addHeader("X-Clear402-Ticket",ticket);
  if (body.length()) http.addHeader("Content-Type","application/json");
  int status=body.length()?http.POST(body):http.GET();
  if (status==402 && http.header("X-Cashu")!=contract::challenge) status=-2;
  if (status==200 || ((!strcmp(path,brief::endpoint) || !strcmp(path,brief::gdeltEndpoint) || !strcmp(path,daily::endpoint)) && (status==402 || status==410 || status==502))) {
    if (http.getSize()>32768 || deserializeJson(out,http.getStream()) || out.overflowed()) status=-3;
  }
  http.end();
  return status;
}

// A recovery needs the original edition, even after the feed snapshot expires.
// Only new purchases ask for fresh reporting. Never replace a saved quote.
bool briefing(bool reuse,const JsonDocument &session,const char *active,int amount,
              int required,tender::Plan &plan,String &offer,String &id,String &cut,brief::Route route) {
  const bool collection=route==brief::Route::Collection;
  const bool gdelt=route==brief::Route::Gdelt;
  JsonDocument t;
  // Confirm the originally reviewed GDELT edition, even across a feed refresh.
  if (reuse) {
    if (request(daily::termsPath(route),"",t)!=200 || t["challenge"]!=contract::challenge ||
        !(collection?daily::matches(t.as<JsonVariantConst>()):brief::matches(t.as<JsonVariantConst>(),gdelt))) return false;
  } else {
    if (request(daily::purchasePath(route),"{}",t)!=402 ||
        !(collection?daily::current(t.as<JsonVariantConst>(),time(nullptr)):brief::current(t.as<JsonVariantConst>(),time(nullptr),gdelt))) return false;
    id=t["edition_id"].as<String>();
    cut=collection?t["date"].as<String>()+"T00:00:00Z":t["cutoff"].as<String>();
    if (!contract::hexKey(id.c_str()) || !brief::timestamp(cut.c_str())) return false;
  }
  if (!tender::choose(t.as<JsonVariantConst>(),session,active,amount,required,plan)) return false;
  if (plan.amount>1) {
    offer=t["change"]["quote"].as<String>();
    if (!contract::hexKey(offer.c_str())) return false;
  }
  return true;
}

bool quote(const String& body, bool &early, int amount, String &offer,
           const JsonDocument &session,const char *active,int required,tender::Plan &plan) {
  JsonDocument t;
  if (request(terms,"",t)!=200 || !contract::matches(t.as<JsonVariantConst>())) return false;
  early=t["early_reply"].as<bool>();
  if (!tender::choose(t.as<JsonVariantConst>(),session,active,amount,required,plan)) return false;
  if (plan.amount>1) {
    offer=t["change"]["quote"].as<String>();
    if (offer.length()!=64) return false;
  }
  t.clear();
  return request(chat,body,t)==402;
}
}
