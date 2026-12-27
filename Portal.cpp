#include "Portal.h"
#include "Details.h"
#include "Photos.h"
#include "Airports.h"
#include "LastAirport.h"
#include "WebDashboard.h"
#include "LivePageData.h"
#include "WebGuard.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_random.h>

namespace tracker {
namespace {
constexpr char storage[] = "flight-tracker";
constexpr char key[] = "settings-v1";
constexpr char optionsKey[] = "options-v4";
constexpr char listsKey[] = "airport-lists";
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

bool saveAirportLists(const airports::AirportLists& lists) {
  Preferences prefs;
  return prefs.begin(storage,false) && lists.save(prefs,listsKey);
}

void loadAirportLists(airports::AirportLists& lists) {
  Preferences prefs;
  if (prefs.begin(storage,true) && prefs.isKey(listsKey)) lists.load(prefs,listsKey);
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
  // The previous intro switch could be saved without a display record.
  // Leave old keys untouched and migrate on the next successful save.
  const char* name=optionsKey;
  size_t n=sizeof o;
  if (!prefs.isKey(optionsKey)) {
    if (prefs.isKey("options-v3")) { name="options-v3"; n=web::v3Size; }
    else {
      if (prefs.isKey("intro-sound")) o.introSound=prefs.getBool("intro-sound",true);
      if (prefs.isKey("options-v2")) { name="options-v2"; n=web::v2Size; }
      else { name="options-v1"; n=web::legacySize; }
    }
  }
  uint8_t raw[sizeof o];
  return prefs.getBytesLength(name)==n && prefs.getBytes(name,raw,n)==n &&
         web::decodeOptions(o,raw,n,o.introSound);
}

bool saveOptions(const Options& o) {
  Preferences prefs;
  return validOptions(o) && prefs.begin(storage,false) &&
         prefs.putBytes(optionsKey,&o,sizeof o)==sizeof o;
}

namespace portal {
namespace {
const IPAddress ip(192,168,4,1);
WebServer server(80);
Settings prior;
Options currentOptions;
airports::AirportLists currentLists;
char network[16]{}, passcode[13]{}, token[web::keySize+1]{};
bool lan,keepStation,hasName;
web::SetupSession session;
uint32_t setupIP;
void randomKey(char* key) {
  snprintf(key,web::keySize+1,"%08x%08x%08x",unsigned(esp_random()),unsigned(esp_random()),unsigned(esp_random()));
}
void startName() {
  hasName=MDNS.begin(web::dashboardName);
  if (hasName) MDNS.addService("http","tcp",80);
}
void stopName() {
  if (hasName) MDNS.end();
  hasName=false;
}

void reply(int code, const String& body, bool page=false) {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("Referrer-Policy","no-referrer");
  server.sendHeader("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                    "connect-src 'self'; frame-ancestors 'none'; form-action 'self'; base-uri 'none'");
  server.send(code,page ? "text/html; charset=utf-8" : "text/plain; charset=utf-8",body);
}

bool accessPointClient() {
  return !lan && server.client().localIP()==ip &&
         web::hostMatches(server.hostHeader().c_str(),"192.168.4.1");
}

bool localHost() {
  if (!session.accepts(millis())) return false;
  if (!lan) return accessPointClient();
  uint32_t peer=server.client().remoteIP(), local=WiFi.localIP(), mask=WiFi.subnetMask();
  return mask && (peer&mask)==(local&mask) && web::hostMatches(server.hostHeader().c_str(),network);
}

// The landing page contains no coordinates, preferences or credentials.
// Strip the QR fragment from history and exchange it in the POST body.
const char entry[] = R"ENTRY(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Flight Tracker</title><style>body{color:#eef7fa;background:#071525;max-width:26rem;margin:10vh auto;padding:1rem;font:1rem/1.5 system-ui}h2{color:#68edd1}</style>
<h2>Flight Tracker</h2><p id="hint">Scan the QR code under More → Wi-Fi on your tracker.</p>
<form method="post" action="/settings"><input type="hidden" name="token"></form>
<script>
function openSettings(){
  const k=location.hash.slice(1);
  if(location.hash)history.replaceState(null,'','/');
  if(!/^[0-9a-f]{24}$/.test(k))return;
  const f=document.forms[0];f.elements.token.value=k;f.submit();
}
if(navigator.language.startsWith('fr'))document.getElementById('hint').textContent='Scannez le code QR sous Plus → Wi-Fi sur le radar.';
addEventListener('hashchange',openSettings);openSettings();
</script></html>)ENTRY";

void show() {
  if (!localHost()) return reply(403,"Open setup on the tracker.");
  if (lan && server.method()==HTTP_GET) return reply(200,entry,true);
  if (lan && (!*prior.ssid || !web::sessionMatches(token,server.arg("token").c_str())))
    return reply(403,"Scan the current QR on the tracker.");
  const Options& o=currentOptions;
  char config[512];
  snprintf(config,sizeof config,
           "{lan:%u,theme:%u,brightness:%u,sleep:%u,altitude:%u,zoom:%u,cycle:%u,metric:%u,labels:%u,"
           "trails:%u,estimate:%u,alerts:%u,sound:%u,autoDim:%u,utcOffset:%d,nightStart:%u,nightEnd:%u,map:%u,"
           "autoZoom:%u,french:%u,eastern:%u,category:%u,retention:%u,volume:%u,introSound:%u,confirmSound:%u,watch:'%s',",
           lan,o.theme,o.brightness,o.sleep,o.altitude,o.zoom,o.cycle,o.metric,o.labels,o.trails,o.estimate,
           o.alerts,o.sound,o.autoDim,o.utcOffset,o.nightStart,o.nightEnd,o.map,
           o.autoZoom,o.french,o.eastern,o.category,o.retention,o.volume,o.introSound,o.confirmSound,o.watch);
  String html(form);
  html.replace("@token",token);
  html.replace("@paired",prior.ssid[0] ? "true" : "false");
  html.replace("@keep",prior.ssid[0] ? "Keep saved Wi-Fi" : "Stay in demo mode");
  html.replace("@label",prior.label);
  html.replace("@lat",String(prior.center.lat,6));
  html.replace("@lon",String(prior.center.lon,6));
  // Keep private lists on the authorized settings form, outside the public
  // directory download and the read-only live viewer.
  char stars[160],history[50];
  currentLists.favorites.format(stars);
  currentLists.recent.format(history);
  String fields(config);
  if (airports::byCode(prior.label)>=0) fields+="airportLabel:true,";
  fields+="remaining:";
  fields+=String(session.remaining(millis()));
  fields+=",";
  fields+="airFavorites:'";
  fields+=stars;
  fields+="',airRecent:'";
  fields+=history;
  fields+="',airMaps:'";
  fields+=airports::mappedCodes();
  fields+="'}";
  html.replace("@options",fields);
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
  o.introSound = server.hasArg("introSound");
  o.confirmSound = server.hasArg("confirmSound");
  o.autoDim = server.hasArg("autoDim");
  o.map = server.hasArg("map");
  o.autoZoom = server.hasArg("autoZoom");
  o.french = server.hasArg("french");
  o.eastern = server.hasArg("eastern");
  auto watch = server.arg("watch");
  watch.trim();
  watch.toUpperCase();
  memset(o.watch,0,sizeof o.watch);
  return copyField(o.watch,watch) && readNumber("metric",o.metric) && readNumber("volume",o.volume) &&
         readNumber("category",o.category) && readNumber("retention",o.retention) &&
         readNumber("theme",o.theme) && readNumber("brightness",o.brightness) &&
         readNumber("sleep",o.sleep) && readNumber("altitude",o.altitude) &&
         readNumber("zoom",o.zoom) && readNumber("cycle",o.cycle) &&
         readNumber("utcOffset",o.utcOffset) && readNumber("nightStart",o.nightStart) &&
         readNumber("nightEnd",o.nightEnd) && validOptions(o);
}

void submit() {
  if (!localHost() || server.arg("token")!=token) return reply(403,"Scan the current dashboard QR.");
  if (lan && (!*prior.ssid || !server.hasArg("keep") || server.hasArg("ssid") || server.hasArg("pass")))
    return reply(403,"Use Change Wi-Fi on the tracker.");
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
  auto lists=currentLists;
  if (server.hasArg("airFavorites")) {
    String stars=server.arg("airFavorites");
    if (stars.length()!=strlen(stars.c_str()) || !lists.favorites.parse(stars.c_str()))
      return reply(400,"Check the favorite airport codes.");
  }
  const bool moved=!demo && (s.center.lat!=prior.center.lat || s.center.lon!=prior.center.lon || strcmp(s.label,prior.label));
  if (moved) lists.remember(s.label,s.center.lat,s.center.lon);
  const bool changed=memcmp(&lists,&currentLists,sizeof lists)!=0;
  if (!saveOptions(o)) return reply(500,"Could not save display settings.");
  if (changed && !saveAirportLists(lists)) {
    saveOptions(currentOptions);
    return reply(500,"Could not save the airport lists.");
  }
  if (!demo && !save(s)) {
    if (changed) saveAirportLists(currentLists);
    saveOptions(currentOptions);
    return reply(500,"Could not save network settings.");
  }
  // A new home selected on the phone replaces the previous airport override.
  if (moved) saveStation(s,"");
  if (lan) {
    prior=s;
    currentOptions=o;
    currentLists=lists;
    char history[50];
    currentLists.recent.format(history);
    server.sendHeader("X-Recent-Airports",history);
  }
  reply(200,lan?"Saved. The tracker is still connected.":"Saved. The tracker will restart. You can reconnect to your usual Wi-Fi.");
  session.saved(lan,millis());
}

void finishSetup() {
  if (!lan || !localHost() || session.state!=web::SetupSession::Applied ||
      !web::sessionMatches(token,server.arg("token").c_str()))
    return reply(403,"Scan the current dashboard QR.");
  reply(200,"OK");
  session.finish(millis());
}
} // namespace

// The viewer and setup server share no routes or authentication state. This
// keeps live flight access separate from settings.
namespace {
WebServer viewer(80);
web::LiveGate gate;
uint32_t station, mask;
char address[16]{}, code[web::keySize+1]{};
bool running=false;
View* sample=nullptr;

bool fromLocalPhone() {
  auto h=viewer.hostHeader();
  uint32_t peer=viewer.client().remoteIP();
  return liveOpen() && mask!=0 && (peer & mask)==(station & mask) &&
         web::hostMatches(h.c_str(),address);
}

void privateHeaders() {
  viewer.sendHeader("Cache-Control","no-store");
  viewer.sendHeader("Referrer-Policy","no-referrer");
  viewer.sendHeader("X-Content-Type-Options","nosniff");
  viewer.sendHeader("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                    "connect-src 'self'; img-src blob: https://t.plnspttrs.net; frame-ancestors 'none'; form-action 'none'; base-uri 'none'");
}

void landing() {
  privateHeaders();
  if (!fromLocalPhone()) return viewer.send(403,"text/plain","Access denied");
  viewer.sendHeader("Content-Encoding","gzip");
  viewer.send_P(200,"text/html; charset=utf-8",
                reinterpret_cast<const char*>(livePageGzip),sizeof livePageGzip);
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
    // Only the local fallback uses this buffer. Planespotters previews are
    // fetched from their original URL by the browser, never proxied here.
    if (!extra.photo || *extra.photo->source || !extra.photo->validSize())
      return viewer.send(404,"text/plain","No thumbnail");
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

// The browser names a visible flight and an endpoint. Never accept a
// location, a directory index or a request to change preferences over HTTP.
void requestAirport() {
  if (!authorized()) return;
  const auto hex=viewer.arg("hex"), call=viewer.arg("callsign"), airport=viewer.arg("code");
  if (hex.length()!=strlen(hex.c_str()) || call.length()!=strlen(call.c_str()) ||
      airport.length()!=strlen(airport.c_str())) return viewer.send(400,"text/plain","Invalid field");
  const auto* plane=visibleAircraft(*sample,hex.c_str());
  if (!plane) return viewer.send(404,"text/plain","Flight unavailable");
  const auto extra=lookupDetails(*plane,false);
  const int status=proposeAirport(*sample,*plane,extra.route,call.c_str(),airport.c_str());
  viewer.send(status,"text/plain",status==202?"Confirm on tracker":
              status==409?"Open Radar or Live":"Airport unavailable");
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
  if (session.active() || v.demo || WiFi.status()!=WL_CONNECTED) return false;
  if (running) stopLive();
  station=WiFi.localIP();
  mask=WiFi.subnetMask();
  if (!station || !mask) return false;
  WiFi.localIP().toString().toCharArray(address,sizeof address);
  randomKey(code);
  startName();
  static bool routes=false;
  if (!routes) {
    static const char* headers[]={"X-View-Code"};
    viewer.collectHeaders(headers,1);
    viewer.on("/",HTTP_GET,landing);
    viewer.on("/traffic",HTTP_GET,dispatch);
    viewer.on("/detail",HTTP_GET,[]{details(false);});
    viewer.on("/photo",HTTP_GET,[]{details(true);});
    viewer.on("/airport",HTTP_POST,requestAirport);
    viewer.onNotFound([]{ viewer.send(404,"text/plain","Unknown request"); });
    routes=true;
  }
  viewer.begin();
  gate.open(millis());
  running=true;
  return true;
}

const char* liveHost() { return address; }
const char* liveKey() { return code; }
int liveSeconds() { return running ? gate.seconds(millis()) : 0; }
bool liveOpen() { return liveSeconds()!=0; }

void stopLive() {
  if (!running) return;
  viewer.client().stop();
  viewer.stop();
  stopName();
  running=false;
  gate={};
  memset(code,0,sizeof code);
  address[0]=0;
}

void tickLive(View& v) {
  if (!running) return;
  if (!liveOpen() || session.active() || v.demo || WiFi.status()!=WL_CONNECTED ||
      uint32_t(WiFi.localIP())!=station || uint32_t(WiFi.subnetMask())!=mask) {
    stopLive();
    return;
  }
  sample=&v;
  viewer.handleClient();
  sample=nullptr;
}

// On a configured tracker, keep the station associated and the feed running.
// The temporary WPA2 network is reserved for first use and network changes.
bool begin(const Settings& current,const Options& options,int airport,bool useLan,
           const airports::AirportLists& lists) {
  stopLive();
  lan=useLan;
  if (lan) {
    if (WiFi.status()!=WL_CONNECTED || !uint32_t(WiFi.localIP()) || !uint32_t(WiFi.subnetMask())) return false;
    setupIP=WiFi.localIP();
    WiFi.localIP().toString().toCharArray(network,sizeof network);
  } else {
    WiFi.persistent(false);
    keepStation=*current.ssid;
    if (!WiFi.mode(keepStation?WIFI_AP_STA:WIFI_AP)) return false;
    constexpr char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    for (size_t i=0;i<sizeof passcode-1;i++) passcode[i]=alphabet[esp_random()&31];
    snprintf(network,sizeof network,"Flight-%04X",unsigned(esp_random()&0xffff));
    if (!WiFi.softAP(network,passcode,1,0,1,false,WIFI_AUTH_WPA2_PSK,WIFI_CIPHER_TYPE_CCMP) ||
        !WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0))) {
      end();
      return false;
    }
  }
  randomKey(token);
  startName();
  currentOptions = validOptions(options) ? options : Options{};
  currentLists=lists;
  prior = valid(current) ? current : Settings{};
  if (airport>=0 && airport<airports::count()) {
    const auto selected=airports::get(airport);
    prior.center={selected.lat,selected.lon};
    snprintf(prior.label,sizeof prior.label,"%s",selected.code());
  }
  static bool routes = false;
  if (!routes) {
    server.on("/", HTTP_GET, show);
    server.on("/settings",HTTP_POST,show);
    server.on("/airports.tsv",HTTP_GET,[]{
      if (!localHost()) return reply(403,"Open setup on the tracker.");
      server.sendHeader("Content-Encoding","gzip");
      server.sendHeader("Cache-Control","no-store");
      server.send_P(200,"text/tab-separated-values; charset=utf-8",
                    reinterpret_cast<const char*>(airports::gzipData()),airports::gzipSize());
    });
    server.on("/save", HTTP_POST, submit);
    server.on("/done", HTTP_POST, finishSetup);
    server.onNotFound([] { reply(404, "Open setup on the tracker."); });
    routes = true;
  }
  server.begin();
  session.open(millis());
  return true;
}

const char* name() { return network; }
const char* password() { return passcode; }
bool closing() { return session.state==web::SetupSession::Closing; }
bool onLan() { return session.active() && lan; }
uint32_t remaining(uint32_t now) { return session.remaining(now); }
bool named() { return hasName; }
const char* setupKey() { return token; }
bool takeSettings(Settings& home,Options& options,airports::AirportLists& lists) {
  if (!onLan() || !session.take()) return false;
  home=prior;
  options=currentOptions;
  lists=currentLists;
  return true;
}

bool tick() {
  if (!session.accepts(millis())) return false;
  if (lan) {
    if (WiFi.status()!=WL_CONNECTED || !uint32_t(WiFi.localIP())) return false;
    if (uint32_t(WiFi.localIP())!=setupIP) {
      setupIP=WiFi.localIP();
      WiFi.localIP().toString().toCharArray(network,sizeof network);
      randomKey(token);
    }
  }
  server.handleClient();
  return session.state==web::SetupSession::Pending;
}

bool replySent() { return session.canClose(millis()); }

void end() {
  session={};
  server.client().stop();
  server.stop();
  stopName();
  if (!lan) WiFi.mode(keepStation?WIFI_STA:WIFI_OFF);
  lan=keepStation=false;
  memset(network,0,sizeof network);
  prior = Settings{};
  memset(passcode, 0, sizeof passcode);
  memset(token, 0, sizeof token);
}
}
}
