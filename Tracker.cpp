#include "Tracker.h"
#include "Feed.h"
#include "Portal.h"
#include "Screen.h"
#include "Book.h"
#include "Journal.h"
#include "Speaker.h"
#include "Routes.h"
#include "WebGuard.h"
#include "WebUpdate.h"
#include "Workshop.h"
#include <Preferences.h>
#include <new>

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_app_desc.h>
#include <time.h>

namespace tracker {
namespace {
constexpr char version[] = "0.9.0";
constexpr uint32_t pollMs = 15000, setupMs = 300000;
constexpr int backlight = 1;
Arduino_ESP32QSPI bus(45, 47, 21, 48, 40, 39); // CS, clock, D0..D3
Arduino_NV3041A lcd(&bus, GFX_NOT_DEFINED, 0, true);
TAMC_GT911 panel(8, 4, 3, 38, width, height);  // SDA, SCL, INT, reset
uint16_t* pixels;
Settings settings;
View ui;
Touch touch;
bool panelReady, checksPassed, configured, needsDraw = true, setupOpen, setupFailed;
bool wasConnected, synced, haveFeed;
uint32_t lastDraw, lastTouch, lastLog, lastDemo, lastJoin, setupStart, lastFeed;
uint32_t retryMs, lastAttempt, clockStart;
uint32_t frames, taps;
char build[20]{};
bool pwm,optionsDirty;
int lastLevel=-1;
uint32_t changedAt=0;

void loadBook() {
  if (void* storage=ps_malloc(sizeof(Book))) {
    ui.book=new(storage) Book;
    strcpy(ui.book->watch,ui.options.watch);
    if (configured) {
      ui.storage=journal::begin(*ui.book,ui.options.retention);
      Serial.printf("[journal] %s restored=%d\n",ui.storage?"ready":"RAM only",ui.book->used);
    }
    auto& favorites=ui.book->favorites;
    Preferences p;
    if (p.begin("flight-tracker",true) && p.getBytesLength("favorites")==sizeof favorites) {
      if (p.getBytes("favorites",&favorites,sizeof favorites)!=sizeof favorites || !favorites.valid())
        favorites=Favorites{};
    }
  }
}

void saveFavorites() {
  if (!ui.book) return;
  auto& favorites=ui.book->favorites;
  Preferences p;
  if (!p.begin("flight-tracker",false) || p.putBytes("favorites",&favorites,sizeof favorites)!=sizeof favorites)
    ui.announce("Could not save favorites");
}

void flushOptions() {
  if (optionsDirty && !saveOptions(ui.options)) ui.announce("Settings save failed");
  optionsDirty=false;
}

void light() {
  int level=ui.brightness();
  if (level==lastLevel) return;
  if (pwm) ledcWrite(backlight,level*255/100);
  else digitalWrite(backlight,level?HIGH:LOW);
  lastLevel=level;
}

struct Job {
  Traffic* destination=nullptr; // nullptr for a callsign lookup
  Aircraft plane{};
};
struct Lookup {
  char callsign[10]{};
  Route route{};
  uint32_t arrived=0;
};
Lookup recent[12];
int nextRoute=0;
uint32_t lastRoute=0;

// Only the main loop owns the displayed snapshot. The worker receives the
// other buffer and publishes a result through a queue after all writes finish.
Traffic buffers[2];
Traffic* spare = &buffers[1];
struct Result { const char* error=nullptr; Lookup lookup{}; };
QueueHandle_t jobs, results;
bool busy;
void networkTask(void*) {
  for (;;) {
    Job job;
    if (xQueueReceive(jobs,&job,portMAX_DELAY)==pdTRUE) {
      Result result;
      if (job.destination) result.error=fetchFeed(settings.center,*job.destination);
      else {
        strcpy(result.lookup.callsign,job.plane.callsign);
        fetchRoute(job.plane,result.lookup.route);
      }
      xQueueSend(results,&result,portMAX_DELAY);
    }
  }
}

void publish() {
  Traffic* previous = spare == buffers ? &buffers[1] : &buffers[0];
  ui.update(*spare);
  spare = previous;
  if (ui.book) {
    bool alert=ui.book->observe(ui);
    if (configured) journal::tick(*ui.book,ui.options.retention,ui.now);
    if (alert && ui.options.sound && !ui.demo && !chirp()) ui.announce("Speaker unavailable");
    if (ui.logStart>=ui.book->listSize(ui.logTab)) ui.logStart=0;
  }
  needsDraw = true;
}

bool readGT(uint16_t address, uint8_t* data, size_t count) {
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(address));
  Wire.write(lowByte(address));
  if (Wire.endTransmission(false) ||
      Wire.requestFrom(uint8_t(GT911_ADDR1),count)!=count) return false;
  for (size_t i=0; i<count; ++i) data[i] = Wire.read();
  return true;
}

bool beginGT() {
  if (!Wire.setBufferSize(256)) return false; // GT911 configuration spans 185 bytes.
  panel.begin(GT911_ADDR1);
  Wire.setClock(400000);
  Wire.setTimeOut(10);
  for (int i=0; i<4; ++i) {
    uint8_t id[4];
    if (readGT(GT911_PRODUCT_ID,id,sizeof id) && !memcmp(id,"911",3)) return true;
    delay(15);
  }
  return false;
}

Action pollTouch() {
  uint8_t data[14];
  if (!panelReady || !readGT(GT911_POINT_INFO,data,sizeof data) || !(data[0]&0x80))
    return Action::None;
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(GT911_POINT_INFO));
  Wire.write(lowByte(GT911_POINT_INFO));
  Wire.write(uint8_t(0));
  if (Wire.endTransmission()) return Action::None;
  return touch.report(data,ui,sizeof data);
}

// Exercise the device's parser, touch path and actual framebuffer at boot.
// The synthetic reports never enter a live snapshot or change preferences.
bool selfCheck() {
  static constexpr char sample[] = R"({"ac":[
    {"hex":"123456","flight":" TST42 ","lat":45.5,"lon":-73.74,"track":42,"alt_baro":7500},
    {"hex":"111111","lat":45.47,"lon":-73.74,"alt_baro":"ground"}]})";
  if (parseFeed(sample,sizeof sample-1,{45.4706,-73.7408},*spare) ||
      spare->count!=1 || strcmp(spare->planes[0].callsign,"TST42")) return false;
  View check;
  check.update(*spare);
  Touch input;
  const uint8_t list[] = {0x81,0,170,0,245,0}, up[] = {0x80,0,0,0,0,0};
  const uint8_t row[] = {0x81,0,90,0,45,0};
  if (input.report(list,check)!=Action::Repaint || check.page!=Page::Flights ||
      input.report(row,check)!=Action::None) return false;
  input.report(up,check);
  input.report(row,check);
  draw(pixels,check);
  return check.page==Page::Radar && check.count()==1 && pixels[0]!=pixels[300];
}

void join() {
  if (!configured) return;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(settings.ssid,settings.password);
  lastJoin = millis();
  ui.status = "Joining Wi-Fi";
  wasConnected = synced = false;
}

void receive(uint32_t now) {
  Result r;
  if (!busy || xQueueReceive(results,&r,0)!=pdTRUE) return;
  busy = false;
  if (r.lookup.callsign[0]) {
    r.lookup.arrived=now;
    recent[nextRoute]=r.lookup;
    nextRoute=(nextRoute+1)%12;
    needsDraw=true;
    return;
  }
  lastAttempt = now;
  if (r.error) {
    retryMs = retryMs < 30000 ? 30000 : retryMs < 150000 ? retryMs*2 : 300000;
    ui.status = r.error;
    Serial.printf("[feed] %s retry=%lus\n",r.error,(unsigned long)retryMs/1000);
  } else {
    publish();
    retryMs = pollMs;
    lastFeed = now;
    haveFeed = true;
    ui.status = nullptr;
    Serial.printf("[feed] adsb.fi OK aircraft=%d\n",ui.traffic->count);
  }
  needsDraw = true;
}

// Only a visible, current detail card can request a route. The cache is
// volatile, includes unsuccessful responses, and never stores a position.
void routeForSelection(uint32_t now) {
  if (ui.page!=Page::Detail || ui.history || ui.lost || ui.status || !haveFeed) return;
  if (!routeEligible(ui.detail)) {
    strcpy(ui.routeLabel,"Unavailable");
    return;
  }
  for (const auto& hit:recent) {
    if (strcmp(hit.callsign,ui.detail.callsign) || now-hit.arrived>=900000) continue;
    ui.route=hit.route;
    if (hit.route.from[0])
      snprintf(ui.routeLabel,sizeof ui.routeLabel,"%s  >  %s",hit.route.from,hit.route.to);
    else strcpy(ui.routeLabel,"Unavailable");
    return;
  }
  ui.routeLabel[0]=0;
  if (!busy && now-lastRoute>=5000) {
    Job job;
    job.plane=ui.detail;
    if (xQueueSend(jobs,&job,0)==pdTRUE) { busy=true; lastRoute=now; }
  }
}

void live(uint32_t now) {
  if (haveFeed) {
    ui.age = (now-lastFeed)/1000;
    if (ui.age >= 90) {
      // A network outage must never turn a last-known position into live traffic.
      haveFeed = false;
      ui.clear();
      ui.status = "Feed expired";
      needsDraw = true;
    } else if (ui.age >= 30 && !ui.status) ui.status = "Stale data";
  }
  if (WiFi.status()!=WL_CONNECTED) {
    if (wasConnected || now-lastJoin > 15000) ui.status = "Wi-Fi offline";
    wasConnected = false;
    if (!busy && now-lastJoin >= 30000) {
      WiFi.reconnect();
      lastJoin = now;
    }
    return;
  }
  if (!wasConnected) {
    wasConnected = true;
    configTime(0,0,"pool.ntp.org","time.cloudflare.com","time.google.com");
    clockStart = now;
    ui.status = "Syncing clock";
    synced = false;
    needsDraw = true;
  }
  // Certificate validation needs UTC. Never fall back to unverified HTTP.
  if (time(nullptr) < 1735689600) {
    if (now-clockStart >= 30000) ui.status = "NTP unavailable";
    if (now-clockStart >= 120000) {
      configTime(0,0,"pool.ntp.org","time.cloudflare.com","time.google.com");
      clockStart = now;
    }
    return;
  }
  if (!synced) {
    ui.status = "Waiting for feed";
    synced = true;
  }
  if (!jobs) { ui.status = "Worker unavailable"; return; }
  Job job;
  job.destination=spare;
  if (!busy && now-lastAttempt>=retryMs && xQueueSend(jobs,&job,0)==pdTRUE) {
    busy = true;
    if (!haveFeed) ui.status = "Loading flights";
  }
  routeForSelection(now);
}

void display(uint32_t now) {
  if (ui.page==Page::Setup) {
    const char* wait = setupFailed ? "Could not start Wi-Fi" : "Starting setup...";
    drawSetup(pixels,setupOpen ? portal::name() : nullptr,setupOpen ? portal::password() : wait,
              now-setupStart<setupMs ? int((setupMs-(now-setupStart)+999)/1000) : 0,
              portal::progress(),portal::error(),ui.options.french);
  } else draw(pixels,ui);
  lcd.draw16bitRGBBitmap(0,0,pixels,width,height);
  ++frames;
  lastDraw = now;
  needsDraw = false;
}

void cancelSetup() {
  if (setupOpen || setupFailed) {
    portal::end();
    join();
  }
  setupOpen = setupFailed = false;
  ui.page = Page::Radar;
  needsDraw = true;
}

void diagnostics() {
  Serial.printf("[tracker] v%s build=%s GT911=%s self=%s frames=%lu taps=%lu mode=%s visible=%d heap=%lu\n",
                version,build,panelReady?"OK":"FAIL",checksPassed?"PASS":"FAIL",
                (unsigned long)frames,(unsigned long)taps,
                ui.page==Page::Setup?"setup":ui.demo?"demo":ui.status?ui.status:"live",
                ui.count(),(unsigned long)ESP.getFreeHeap());
}
} // namespace

void begin() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  Serial.setTxTimeoutMs(5);
#endif
  esp_app_get_elf_sha256(build,sizeof build);
  pinMode(backlight,OUTPUT);
  digitalWrite(backlight,LOW);
  if (!lcd.begin(32000000) || lcd.width()!=width || lcd.height()!=height) {
    Serial.println("[boot] NV3041A failed");
    return;
  }
  pixels = static_cast<uint16_t*>(ps_malloc(width*height*sizeof(uint16_t)));
  if (!pixels) {
    lcd.fillScreen(0);
    lcd.setTextSize(2);
    lcd.setTextColor(0xffff);
    lcd.setCursor(15,120);
    lcd.print("Enable OPI PSRAM");
    digitalWrite(backlight,HIGH);
    return;
  }
  cacheMap(static_cast<uint16_t*>(ps_malloc(width*height*sizeof(uint16_t))));
  panelReady = beginGT();
  checksPassed = selfCheck();
  spare->count = 0;
  Serial.printf("[boot] Flight Tracker %s build=%s NV3041A=480x272 GT911=%s PSRAM=%lu\n",
                version,build,panelReady?"OK":"FAIL",(unsigned long)ESP.getPsramSize());
  Serial.printf("[check] parser + touch reports + framebuffer %s\n",checksPassed?"PASS":"FAIL");
  Serial.printf("[boot] %s OTA=%s\n",web::marker,portal::ota::available()?"ready":"unavailable");
  configured = loadSettings(settings);
  loadOptions(ui.options);
  loadBook();
  ui.origin=settings.center;
  ui.demo = !configured;
  ui.label = settings.label;
  if (configured) {
    jobs = xQueueCreate(1,sizeof(Job));
    results = xQueueCreate(1,sizeof(Result));
    if (!jobs || !results ||
        xTaskCreatePinnedToCore(networkTask,"adsb",16384,nullptr,1,nullptr,0)!=pdPASS) {
      if (jobs) vQueueDelete(jobs);
      if (results) vQueueDelete(results);
      jobs = results = nullptr;
    }
    join();
  } else {
    makeDemo(*spare,0);
    publish();
  }
  display(millis());
  pwm=ledcAttach(backlight,5000,8);
  light();
  diagnostics();
}

void tick() {
  if (!pixels) { Serial.println("[boot] Check LCD and PSRAM profile"); delay(3000); return; }
  if (portal::restarting()) {
    if (portal::tick()) {
      if (configured && ui.book) journal::flush(*ui.book);
      ESP.restart();
    }
    delay(3);
    return;
  }
  uint32_t now=millis();
  time_t timeNow=time(nullptr);
  ui.clockReady=timeNow>=1735689600;
  ui.utc=ui.clockReady ? uint32_t(timeNow) : 0;
  if (ui.advance(now)) needsDraw=true;
  receive(now);
  if (now-lastTouch>=10 && portal::progress()<50) {
    lastTouch=now;
    Action action=pollTouch();
    if (action!=Action::None) { ++taps; needsDraw=true; }
    if (action==Action::Save || action==Action::Preview) {
      if (configured && ui.book && ui.book->retention!=ui.options.retention)
        journal::tick(*ui.book,ui.options.retention,now);
      optionsDirty=true;
      changedAt=now;
      if (action==Action::Preview && !chirp()) ui.announce("Speaker unavailable");
    }
    if (action==Action::Favorite) {
      saveFavorites();
      ui.logStart=0;
    }
    if (action==Action::Configure) {
      flushOptions();
      ui.page=Page::Setup;
      setupStart=now;
      display(now);
    } else if (action==Action::Cancel) {
      cancelSetup();
      now=millis();
    }
  }
  if (optionsDirty && now-changedAt>=1200) flushOptions();
  if (ui.page==Page::Setup) {
    if (!busy && !setupOpen && !setupFailed) {
      setupOpen=portal::begin(settings,ui.options);
      setupFailed=!setupOpen;
      needsDraw=true;
      setupStart=now=millis();
    }
    if (setupOpen) {
      int before=portal::progress();
      portal::tick();
      if (portal::progress()!=before) needsDraw=true;
      if (portal::restarting()) { display(millis()); return; }
    }
    if (portal::progress()>=0) setupStart=now;
    if (now-setupStart>=setupMs) { cancelSetup(); now=millis(); }
  } else if (ui.demo) {
    if (now-lastDemo>=500) {
      makeDemo(*spare,now);
      publish();
      lastDemo=now;
    }
  } else {
    live(now);
    journal::poll();
    ui.storage=journal::ready();
  }
  bool moving=ui.page==Page::Full || ui.page==Page::Radar;
  uint32_t period=moving && !ui.demo && !ui.status && ui.options.estimate && ui.count() ? 95:1000;
  if (!ui.sleeping && (needsDraw || now-lastDraw>=period)) display(now);
  light();
#if FLIGHT_TOUCH_TESTS
  if (ui.page!=Page::Setup) workshop::tick(build,panelReady);
#endif
  if (now-lastLog>=5000) { diagnostics(); lastLog=now; }
  delay(3);
}
} // namespace tracker
