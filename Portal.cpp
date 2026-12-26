#include "Portal.h"
#include "Details.h"
#include "Photos.h"
#include "Airports.h"
#include "LastAirport.h"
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
constexpr char optionsKey[] = "options-v2";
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

bool saveStation(const Settings& home,const char* code) {
  Preferences prefs;
  return prefs.begin(storage,false) && station::save(prefs,"last-airport",home,code);
}

void restoreStation(const Settings& home,View& view) {
  Preferences prefs;
  if (!prefs.begin(storage,true)) return;
  auto a=station::recall(prefs,"last-airport",home);
  if (*a.code()) {
    view.origin={a.lat,a.lon};
    view.label=a.code();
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
  if (!prefs.begin(storage,true)) return false;
  // Leave v0.6's original settings available if an older image is restored.
  const bool legacy=!prefs.isKey(optionsKey);
  const char* name=legacy ? "options-v1" : optionsKey;
  const size_t n=legacy ? web::legacySize : sizeof o;
  uint8_t raw[sizeof o];
  return prefs.getBytesLength(name)==n && prefs.getBytes(name,raw,n)==n &&
         web::decodeOptions(o,raw,n);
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
  char config[512];
  snprintf(config,sizeof config,
           "{theme:%u,brightness:%u,sleep:%u,altitude:%u,zoom:%u,cycle:%u,metric:%u,labels:%u,"
           "trails:%u,estimate:%u,alerts:%u,sound:%u,autoDim:%u,utcOffset:%d,nightStart:%u,nightEnd:%u,map:%u,"
           "autoZoom:%u,french:%u,eastern:%u,category:%u,retention:%u,watch:'%s'}",
           o.theme,o.brightness,o.sleep,o.altitude,o.zoom,o.cycle,o.metric,o.labels,o.trails,o.estimate,
           o.alerts,o.sound,o.autoDim,o.utcOffset,o.nightStart,o.nightEnd,o.map,
           o.autoZoom,o.french,o.eastern,o.category,o.retention,o.watch);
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
  o.labels = server.hasArg("labels");
  o.trails = server.hasArg("trails");
  o.estimate = server.hasArg("estimate");
  o.alerts = server.hasArg("alerts");
  o.sound = server.hasArg("sound");
  o.autoDim = server.hasArg("autoDim");
  o.map = server.hasArg("map");
  o.autoZoom = server.hasArg("autoZoom");
  o.french = server.hasArg("french");
  o.eastern = server.hasArg("eastern");
  auto watch = server.arg("watch");
  watch.trim();
  watch.toUpperCase();
  memset(o.watch,0,sizeof o.watch);
  return copyField(o.watch,watch) && readNumber("metric",o.metric) &&
         readNumber("category",o.category) && readNumber("retention",o.retention) &&
         readNumber("theme",o.theme) && readNumber("brightness",o.brightness) &&
         readNumber("sleep",o.sleep) && readNumber("altitude",o.altitude) &&
         readNumber("zoom",o.zoom) && readNumber("cycle",o.cycle) &&
         readNumber("utcOffset",o.utcOffset) && readNumber("nightStart",o.nightStart) &&
         readNumber("nightEnd",o.nightEnd) && validOptions(o);
}

void submit() {
  if (!localHost() || server.arg("token") != token) return reply(403,"Reopen http://192.168.4.1/ and try again.");
  if (progress()>=0) return reply(409,"Firmware update in progress.");
  Options o=currentOptions;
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
    // The setup form rounds to six decimals. An unchanged field must not
    // silently change a more precise Home and clear the last airport.
    if (s.center.lat==String(prior.center.lat,6).toDouble()) s.center.lat=prior.center.lat;
    if (s.center.lon==String(prior.center.lon,6).toDouble()) s.center.lon=prior.center.lon;
  }
  if (!saveOptions(o)) return reply(500,"Could not save display settings.");
  if (!demo && !save(s)) {
    saveOptions(currentOptions);
    return reply(500,"Could not save network settings.");
  }
  // A new home selected on the phone replaces the previous airport override.
  if (!demo && (s.center.lat!=prior.center.lat || s.center.lon!=prior.center.lon || strcmp(s.label,prior.label)))
    saveStation(s,"");
  reply(200,"Saved. The tracker will restart. You can reconnect to your usual Wi-Fi.");
  savedAt = millis();
  saved = true;
}
} // namespace

// The viewer and setup server share no routes or authentication state. This
// prevents changing settings or replacing firmware from the home network.
namespace {
WebServer viewer(80);
web::LiveGate gate;
uint32_t station, mask;
char address[16]{}, code[9]{};
bool running=false;
const View* sample=nullptr;

bool fromLocalPhone() {
  auto h=viewer.hostHeader();
  uint32_t peer=viewer.client().remoteIP();
  return liveOpen() && mask!=0 && (peer & mask)==(station & mask) &&
         (h==address || h==String(address)+":80");
}

void privateHeaders() {
  viewer.sendHeader("Cache-Control","no-store");
  viewer.sendHeader("Referrer-Policy","no-referrer");
  viewer.sendHeader("X-Content-Type-Options","nosniff");
  viewer.sendHeader("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                    "connect-src 'self'; img-src blob:; frame-ancestors 'none'; form-action 'none'; base-uri 'none'");
}

void landing() {
  privateHeaders();
  if (!fromLocalPhone()) return viewer.send(403,"text/plain","Access denied");
  viewer.send_P(200,"text/html; charset=utf-8",livePage);
}

bool authorized() {
  privateHeaders();
  const auto pin=viewer.header("X-View-Code");
  if (sample && gate.accept(millis(),fromLocalPhone(),code,pin.c_str())) return true;
  viewer.send(403,"text/plain","Access denied");
  return false;
}

void details(bool image) {
  if (!authorized()) return;
  if (sample->status || sample->age>=30) return viewer.send(503,"text/plain","No current feed");
  auto hex=viewer.arg("hex");
  const auto* plane=visibleAircraft(*sample,hex.c_str());
  if (!plane) return viewer.send(404,"text/plain","Flight unavailable");
  auto extra=lookupDetails(*plane,!image);
  if (image) {
    if (!extra.photo) return viewer.send(404,"text/plain","No thumbnail");
    return viewer.send_P(200,"image/jpeg",reinterpret_cast<const char*>(extra.photo->jpeg),extra.photo->size);
  }
  constexpr size_t capacity=4096;
  auto* body=static_cast<char*>(ps_malloc(capacity));
  const Route empty{};
  auto n=body?detailSnapshot(*sample,*plane,extra.route?*extra.route:empty,extra.photo,extra.pending,body,capacity):0;
  if (n) viewer.send_P(200,"application/json",body,n);
  else viewer.send(503,"text/plain","Details unavailable");
  free(body);
}

void dispatch() {
  if (!authorized()) return;
  const size_t capacity=256u*(1+sample->count());
  auto* body=static_cast<char*>(ps_malloc(capacity));
  const size_t bytes=liveSnapshot(*sample,liveSeconds(),body,capacity);
  if (bytes) viewer.send_P(200,"application/json",body,bytes);
  else viewer.send(503,"text/plain","No snapshot");
  free(body);
}
} // namespace

bool startLive(const View& v) {
  if (active || v.demo || WiFi.status()!=WL_CONNECTED) return false;
  if (running) stopLive();
  station=WiFi.localIP();
  mask=WiFi.subnetMask();
  if (!station || !mask) return false;
  WiFi.localIP().toString().toCharArray(address,sizeof address);
  snprintf(code,sizeof code,"%08u",unsigned(esp_random()%100000000));
  static bool routes=false;
  if (!routes) {
    static const char* headers[]={"X-View-Code"};
    viewer.collectHeaders(headers,1);
    viewer.on("/",HTTP_GET,landing);
    viewer.on("/traffic",HTTP_GET,dispatch);
    viewer.on("/detail",HTTP_GET,[]{details(false);});
    viewer.on("/photo",HTTP_GET,[]{details(true);});
    viewer.onNotFound([]{ viewer.send(404,"text/plain","Unknown request"); });
    routes=true;
  }
  viewer.begin();
  gate.open(millis());
  running=true;
  return true;
}

const char* liveHost() { return address; }
const char* liveCode() { return code; }
int liveSeconds() { return running ? gate.seconds(millis()) : 0; }
bool liveOpen() { return liveSeconds()!=0; }

void stopLive() {
  if (!running) return;
  viewer.client().stop();
  viewer.stop();
  running=false;
  gate={};
  memset(code,0,sizeof code);
  address[0]=0;
}

void tickLive(const View& v) {
  if (!running) return;
  if (!liveOpen() || active || v.demo || WiFi.status()!=WL_CONNECTED ||
      uint32_t(WiFi.localIP())!=station || uint32_t(WiFi.subnetMask())!=mask) {
    stopLive();
    return;
  }
  sample=&v;
  viewer.handleClient();
  sample=nullptr;
}

bool begin(const Settings& current, const Options& options,int airport) {
  stopLive();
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
  if (airport>=0 && airport<airports::count()) {
    const auto selected=airports::get(airport);
    prior.center={selected.lat,selected.lon};
    snprintf(prior.label,sizeof prior.label,"%s",selected.code());
  }
  saved = false;
  static bool routes = false;
  if (!routes) {
    ota::routes(server,token);
    server.on("/", HTTP_GET, show);
    server.on("/airports.tsv",HTTP_GET,[]{
      if (!localHost()) return reply(403,"Open setup on the tracker.");
      server.sendHeader("Content-Encoding","gzip");
      server.sendHeader("Cache-Control","no-store");
      server.send_P(200,"text/tab-separated-values; charset=utf-8",
                    reinterpret_cast<const char*>(airports::gzipData()),airports::gzipSize());
    });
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
