#include "Portal.h"
#include "WebDashboard.h"
#include "WebGuard.h"
#include "WebUpdate.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

namespace tracker {
namespace {
constexpr char storage[] = "flight-tracker";
constexpr char key[] = "settings-v1";
constexpr char optionsKey[] = "options-v1";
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

bool loadOptions(Options& o) {
  Preferences prefs;
  o = Options{};
  // v1 stores a compact 17-byte record. Reject invalid boolean bytes
  // before loading them into C++ bool objects.
  static_assert(sizeof(Options)==17);
  uint8_t raw[sizeof(Options)];
  if (!prefs.begin(storage,true) || prefs.getBytesLength(optionsKey)!=sizeof raw ||
      prefs.getBytes(optionsKey,raw,sizeof raw)!=sizeof raw) return false;
  for (int i : {6,7,8,9,10,11,12,16}) if (raw[i]>1) return false;
  memcpy(&o,raw,sizeof raw);
  if (validOptions(o)) return true;
  o = Options{};
  return false;
}

bool saveOptions(const Options& o) {
  Preferences prefs;
  return validOptions(o) && prefs.begin(storage,false) &&
         prefs.putBytes(optionsKey,&o,sizeof o)==sizeof o;
}

namespace portal {
namespace {
const IPAddress ip(192,168,4,1);
WebServer server(ip,80);
Settings prior;
Options currentOptions;
char network[12]{}, passcode[13]{}, token[25]{};
bool active, saved;
uint32_t savedAt;

void reply(int code, const String& body, bool page=false) {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                    "connect-src 'self'; frame-ancestors 'none'; form-action 'self'; base-uri 'none'");
  server.send(code,page ? "text/html; charset=utf-8" : "text/plain; charset=utf-8",body);
}

bool localHost() {
  const String host = server.hostHeader();
  return !saved && (host == "192.168.4.1" || host == "192.168.4.1:80");
}

void show() {
  if (!localHost()) return reply(403,"Open http://192.168.4.1/ directly.");
  const bool enabled = ota::available();
  const Options& o=currentOptions;
  char config[320];
  snprintf(config,sizeof config,
           "{theme:%u,brightness:%u,sleep:%u,altitude:%u,zoom:%u,cycle:%u,metric:%u,labels:%u,"
           "trails:%u,estimate:%u,alerts:%u,sound:%u,autoDim:%u,utcOffset:%d,nightStart:%u,nightEnd:%u,map:%u}",
           o.theme,o.brightness,o.sleep,o.altitude,o.zoom,o.cycle,o.metric,o.labels,o.trails,o.estimate,
           o.alerts,o.sound,o.autoDim,o.utcOffset,o.nightStart,o.nightEnd,o.map);
  String html(form);
  html.replace("@token",token);
  html.replace("@paired",prior.ssid[0] ? "true" : "false");
  html.replace("@keep",prior.ssid[0] ? "Keep saved Wi-Fi" : "Stay in demo mode");
  html.replace("@label",prior.label);
  html.replace("@lat",String(prior.center.lat,6));
  html.replace("@lon",String(prior.center.lon,6));
  html.replace("@options",config);
  html.replace("@capacity",String(web::slotSize));
  html.replace("@slot",enabled ? "Dual app slots ready" : "Install the OTA layout by USB first");
  html.replace("@disabled",enabled ? "" : "disabled");
  reply(200,html,true);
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

template<class T>
bool readNumber(const char* name, T& field) {
  const String value = server.arg(name);
  if (!value.length() || value.length()>3) return false;
  const long n = value.toInt();
  if (value!=String(n) || n < -12 || n > 23) return false;
  field = T(n);
  return true;
}

bool readOptions(Options& o) {
  o.metric = server.hasArg("metric");
  o.labels = server.hasArg("labels");
  o.trails = server.hasArg("trails");
  o.estimate = server.hasArg("estimate");
  o.alerts = server.hasArg("alerts");
  o.sound = server.hasArg("sound");
  o.autoDim = server.hasArg("autoDim");
  o.map = server.hasArg("map");
  return readNumber("theme",o.theme) && readNumber("brightness",o.brightness) &&
         readNumber("sleep",o.sleep) && readNumber("altitude",o.altitude) &&
         readNumber("zoom",o.zoom) && readNumber("cycle",o.cycle) &&
         readNumber("utcOffset",o.utcOffset) && readNumber("nightStart",o.nightStart) &&
         readNumber("nightEnd",o.nightEnd) && validOptions(o);
}

void submit() {
  if (!localHost() || server.arg("token") != token) return reply(403,"Reopen http://192.168.4.1/ and try again.");
  if (progress()>=0) return reply(409,"Firmware update in progress.");
  Options o;
  if (!readOptions(o)) return reply(400,"Check your display and tracking options.");
  Settings s;
  const bool keep = server.hasArg("keep");
  if (keep) s = prior;
  else if (!copyField(s.ssid,server.arg("ssid")) || !copyField(s.password,server.arg("pass")))
    return reply(400,"Check the network name and password lengths.");

  const bool demo = keep && !prior.ssid[0];
  if (!demo) {
    String label = server.arg("label");
    label.trim();
    label.toUpperCase();
    if (!label.length()) label = "LOCAL";
    if (!copyField(s.label,label) || !coordinate(server.arg("lat"),s.center.lat) ||
        !coordinate(server.arg("lon"),s.center.lon) || !valid(s))
      return reply(400,"Check your Wi-Fi, coordinates and display name.");
  }
  if (!saveOptions(o)) return reply(500,"Could not save display settings.");
  if (!demo && !save(s)) {
    saveOptions(currentOptions);
    return reply(500,"Could not save network settings.");
  }
  reply(200,"Saved. The tracker will restart. You can reconnect to your usual Wi-Fi.");
  savedAt = millis();
  saved = true;
}
} // namespace

bool begin(const Settings& current, const Options& options) {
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
  currentOptions = validOptions(options) ? options : Options{};
  prior = valid(current) ? current : Settings{};
  saved = false;
  static bool routes = false;
  if (!routes) {
    ota::routes(server,token);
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
  if (!saved || progress()==100) server.handleClient();
  if (ota::advance()) {
    savedAt = millis();
    saved = true;
  }
  return saved && millis() - savedAt >= (progress()==100 ? 2200u : 600u);
}

void end() {
  active = false;
  ota::close();
  server.client().stop();
  server.stop();
  WiFi.mode(WIFI_OFF);
  prior = Settings{};
  memset(passcode, 0, sizeof passcode);
  memset(token, 0, sizeof token);
}
}
}
