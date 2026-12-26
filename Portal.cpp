#include "Portal.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

namespace tracker {
namespace {
constexpr char storage[] = "flight-tracker";
constexpr char key[] = "settings-v1";
constexpr char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";

bool valid(const Settings& s) {
  const size_t n = strnlen(s.password, sizeof s.password);
  return s.ssid[0] && memchr(s.ssid, 0, sizeof s.ssid) &&
         n >= 8 && (n < 64 || (n == 64 && strspn(s.password, "0123456789abcdefABCDEF") == 64)) &&
         s.label[0] && memchr(s.label, 0, sizeof s.label) && !s.label[strspn(s.label, allowed)] &&
         fabs(s.center.lat) <= 90 && fabs(s.center.lon) <= 180;
}

bool save(const Settings& s) {
  // One versioned NVS blob keeps credentials and coordinates together on power loss.
  Preferences prefs;
  return prefs.begin(storage, false) && prefs.putBytes(key, &s, sizeof s) == sizeof s;
}
}

bool loadSettings(Settings& s) {
  Preferences prefs;
  if (prefs.begin(storage, true) && prefs.getBytesLength(key) == sizeof s &&
      prefs.getBytes(key, &s, sizeof s) == sizeof s && valid(s)) return true;
  s = Settings{};
  return false;
}

namespace portal {
namespace {
const IPAddress ip(192, 168, 4, 1);
WebServer server(ip, 80);
Settings prior;
char network[12]{}, passcode[13]{}, token[25]{};
bool active, saved;
uint32_t savedAt;

constexpr char form[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Flight Tracker setup</title>
<style>
*{box-sizing:border-box}body{background:#081728;color:#f3faff;font:16px/1.45 system-ui,sans-serif;margin:auto;max-width:32rem;padding:1.3rem}
h1{font-size:1.65rem;margin:0}h2{font-size:1.1rem;margin:1.5rem 0 .4rem}p{color:#b5cde1;font-size:.92rem;margin:.45rem 0}
label{display:block;margin:.65rem 0}input,button{font:inherit;width:100%;min-width:0;border:1px solid #3b5874;border-radius:.65rem;color:inherit;background:#10263b;padding:.65rem}
input{margin-top:.25rem}input[type=checkbox]{width:auto;accent-color:#67e5ce}button{font-weight:650;cursor:pointer}
.row{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:.5rem}
.go{background:#67e5ce;color:#072538;border:none;margin:1rem 0}button:focus,input:focus{outline:2px solid #67e5ce}
</style>
<h1>Flight Tracker</h1>
<form id="setup" method="post" action="/save" autocomplete="off">
<input type="hidden" name="token" value="@token">
<h2>Wi-Fi</h2>
@keep
<div id="wifi">
<p>Use a secure 2.4 GHz network.</p>
<label>Network name<input name="ssid" required maxlength="32" autocapitalize="none" spellcheck="false"></label>
<label>Password<input name="pass" type="password" required minlength="8" maxlength="64" autocomplete="new-password"></label>
</div>
<h2>Tracking location</h2>
<p>Choose an airport or enter coordinates in decimal degrees. Use a minus sign for south or west.</p>
<div class="row">
<button type="button" data-pos="45.4706,-73.7408">YUL</button>
<button type="button" data-pos="43.6777,-79.6248">YYZ</button>
<button type="button" data-pos="51.4700,-0.4543">LHR</button>
<button type="button" data-pos="40.6413,-73.7781">JFK</button>
</div>
<div class="row">
<label>Latitude<input name="lat" type="number" step="any" min="-90" max="90" value="@lat" required></label>
<label>Longitude<input name="lon" type="number" step="any" min="-180" max="180" value="@lon" required></label>
</div>
<label>Display name (optional)<input name="label" maxlength="8" pattern="[A-Za-z0-9 \-]*" value="@label" placeholder="LOCAL"></label>
<p>Up to 8 letters, digits, spaces or hyphens. Your chosen coordinates are sent to the flight data provider.</p>
<button class="go">Save and restart</button>
</form>
<script>
const f=document.querySelector('form').elements;
function setNetwork(){
  const keep=!!f.keep && f.keep.checked;
  document.querySelector('#wifi').hidden=keep;
  f.ssid.disabled=f.pass.disabled=keep;
}
if(f.keep){f.keep.onchange=setNetwork;setNetwork()}
for(const b of document.querySelectorAll('[data-pos]')) b.onclick=()=>{
  [f.lat.value,f.lon.value]=b.dataset.pos.split(',');
  f.label.value=b.textContent;
};
f.lat.oninput=f.lon.oninput=()=>{if(['YUL','YYZ','LHR','JFK'].includes(f.label.value)) f.label.value=''};
</script></html>)HTML";

void reply(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Content-Security-Policy",
                     "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                     "frame-ancestors 'none'; form-action 'self'; base-uri 'none'");
  server.send(code, "text/html; charset=utf-8", body);
}

bool localHost() {
  const String host = server.hostHeader();
  return host == "192.168.4.1" || host == "192.168.4.1:80";
}

void show() {
  if (!localHost()) return reply(403, "Open http://192.168.4.1/ directly.");
  String html(form);
  html.replace("@token", token);
  html.replace("@keep", prior.ssid[0] ?
      "<label><input type=checkbox name=keep checked> Keep saved Wi-Fi</label>" : "");
  // Only validated display text and numeric coordinates enter the HTML.
  html.replace("@label", prior.label);
  html.replace("@lat", String(prior.center.lat, 6));
  html.replace("@lon", String(prior.center.lon, 6));
  reply(200, html);
}

bool coordinate(const String& text, double& value) {
  if (!text.length() || text.length() > 24 || strspn(text.c_str(), "+-.0123456789") != text.length()) return false;
  char* end;
  value = strtod(text.c_str(), &end);
  return end == text.c_str() + text.length();
}

template<size_t N>
bool copyField(char (&dest)[N], const String& value) {
  if (value.length() >= N || strlen(value.c_str()) != value.length()) return false;
  value.toCharArray(dest, N);
  return true;
}

void submit() {
  if (!localHost() || server.arg("token") != token) return reply(403, "Reopen http://192.168.4.1/ and try again.");
  Settings s;
  if (server.hasArg("keep") && prior.ssid[0]) {
    s = prior;
  } else if (!copyField(s.ssid, server.arg("ssid")) || !copyField(s.password, server.arg("pass"))) {
    return reply(400, "Check the network name and password lengths. Go back to try again.");
  }
  String label = server.arg("label");
  label.trim();
  label.toUpperCase();
  if (!label.length()) label = "LOCAL";
  if (!copyField(s.label, label) || !coordinate(server.arg("lat"), s.center.lat) ||
      !coordinate(server.arg("lon"), s.center.lon) || !valid(s)) {
    return reply(400, "Check your Wi-Fi, coordinates and display name. Go back to try again.");
  }
  if (!save(s)) return reply(500, "Could not save settings. Go back to try again.");
  reply(200, "<meta name=viewport content='width=device-width,initial-scale=1'><h2>Saved</h2>"
             "Flight Tracker is restarting. You can reconnect to your usual Wi-Fi.");
  savedAt = millis();
  saved = true;
}
}

bool begin(const Settings& current) {
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_AP)) return false;
  // Generate fresh session secrets with the radio active. Never send the AP passcode to the browser.
  constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  for (size_t i = 0; i < sizeof passcode - 1; ++i) passcode[i] = alphabet[esp_random() & 31];
  snprintf(network, sizeof network, "Flight-%04X", unsigned(esp_random() & 0xffff));
  snprintf(token, sizeof token, "%08x%08x%08x", unsigned(esp_random()), unsigned(esp_random()), unsigned(esp_random()));
  if (!WiFi.softAP(network, passcode, 1, 0, 1, false, WIFI_AUTH_WPA2_PSK, WIFI_CIPHER_TYPE_CCMP) ||
      !WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0))) {
    end();
    return false;
  }
  prior = valid(current) ? current : Settings{};
  saved = false;
  static bool routes = false;
  if (!routes) {
    server.on("/", HTTP_GET, show);
    server.on("/save", HTTP_POST, submit);
    server.onNotFound([] { reply(404, "Open http://192.168.4.1/ for setup."); });
    routes = true;
  }
  server.begin();
  active = true;
  return true;
}

const char* name() { return network; }
const char* password() { return passcode; }
bool restarting() { return active && saved; }

bool tick() {
  if (!active) return false;
  if (!saved) server.handleClient();
  return saved && millis() - savedAt >= 600;
}

void end() {
  active = false;
  server.client().stop();
  server.stop();
  WiFi.mode(WIFI_OFF);
  prior = Settings{};
  memset(passcode, 0, sizeof passcode);
  memset(token, 0, sizeof token);
}
}
}
