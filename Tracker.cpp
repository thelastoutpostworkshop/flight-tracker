#include "Album.h"
#include "Replay.h"
#include "Movements.h"
#include "Tracker.h"
#include "Version.h"
#include "Feed.h"
#include "Portal.h"
#include "WebGuard.h"
#include "Screen.h"
#include "Book.h"
#include "Journal.h"
#include "Connection.h"
#include "Health.h"
#include "Airports.h"
#include "Map.h"
#include "Speaker.h"
#include "Routes.h"
#include "Photos.h"
#include "Details.h"
#include "Workshop.h"
#include <Preferences.h>
#include <new>

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#if FLIGHT_RESISTIVE
#include "ResistiveTouch.h"
#else
#include <TAMC_GT911.h>
#include <Wire.h>
#endif
#include <esp_app_desc.h>
#include <time.h>
#include <atomic>
#include <esp_sntp.h>

namespace tracker {
namespace {
constexpr int backlight = 1;
Arduino_ESP32QSPI bus(45, 47, 21, 48, 40, 39); // CS, clock, D0..D3
Arduino_NV3041A lcd(&bus, GFX_NOT_DEFINED, 0, true);
#if !FLIGHT_RESISTIVE
TAMC_GT911 panel(8, 4, 3, 38, width, height);  // SDA, SCL, INT, reset
#endif
uint16_t* pixels;
Settings settings;
View ui;
Touch touch;
bool panelReady, checksPassed, configured, needsDraw = true, setupOpen, setupFailed;
Connection connection;
// The network task publishes only a timestamp. UI state, flash and rendering
// stay on the Arduino loop, including during an automatic background update.
std::atomic<uint32_t> syncEpoch{0};
void timeConfirmed(struct timeval* tv) {
  if (tv && tv->tv_sec>=1577836800LL && tv->tv_sec<=UINT32_MAX)
    syncEpoch.store(uint32_t(tv->tv_sec));
}
Health health;
uint32_t lastDraw, lastTouch, lastLog, lastDemo, setupStart;
uint32_t frames, taps;
char build[20]{};
bool pwm,optionsDirty;
uint8_t appliedRetention;
int lastLevel=-1;
uint32_t changedAt=0;
bool introPlaying=false;
int introFrames=0;

void introAudio(uint32_t now) {
  if (ui.page!=Page::Intro && introFrames) {
    Serial.printf("[intro] %d frames in %lu ms\n",introFrames,(unsigned long)(now-ui.introStart));
    introFrames=0;
  }
  if (ui.page==Page::Intro && ui.options.introSound && ui.options.volume) {
    if (!introPlaying) {
      introPlaying=true;
      Serial.printf("[intro] Cabin welcome %d%% I2S %s\n",ui.options.volume*10,
                    startIntroSound(ui.options.volume)?"ready":"unavailable");
    }
    tickIntroSound(now-ui.introStart);
  } else if (introPlaying) {
    stopIntroSound();
    introPlaying=false;
  }
}

void loadBook() {
  if (void* storage=ps_malloc(sizeof(Book))) {
    ui.book=new(storage) Book;
    strcpy(ui.book->watch,ui.options.watch);
    if (configured) {
      ui.storage=journal::begin(*ui.book,ui.options.retention);
      ui.shortLog=!strcmp(journal::mode(),"NVS");
      Serial.printf("[journal] %s restored=%d\n",journal::mode(),ui.book->used);
    }
    auto& favorites=ui.book->favorites;
    Preferences p;
    if (p.begin("flight-tracker",true) && p.getBytesLength("favorites")==sizeof favorites) {
      if (p.getBytes("favorites",&favorites,sizeof favorites)!=sizeof favorites || !favorites.valid())
        favorites=Favorites{};
    }
  }
}

void confirmChange() {
  if (ui.options.confirmSound && ui.options.volume && !playConfirmation(ui.options.volume))
    ui.announce(ui.options.french?"Son indisponible":"Speaker unavailable");
}

void saveFavorites() {
  if (!ui.book) return;
  auto& favorites=ui.book->favorites;
  Preferences p;
  if (!p.begin("flight-tracker",false) || p.putBytes("favorites",&favorites,sizeof favorites)!=sizeof favorites)
    ui.announce("Could not save favorites");
  else confirmChange();
}

bool flushOptions() {
  bool saved=!optionsDirty || saveOptions(ui.options);
  if (!saved) ui.announce("Settings save failed");
  optionsDirty=false;
  return saved;
}

void light() {
  int level=ui.brightness();
  if (level==lastLevel) return;
  if (pwm) ledcWrite(backlight,level*255/100);
  else digitalWrite(backlight,level?HIGH:LOW);
  lastLevel=level;
}

struct Picture {
  Photo* data=nullptr;
  char hex[9]{};
  uint32_t arrived=0;
};
Picture pictures[3];
int nextPicture=0;
char phoneHex[9]{};
uint32_t phoneAt=0;

struct Job {
  char station[5]{};
  bool weatherTest=false;
  Traffic* destination=nullptr;
  Picture* image=nullptr;
#if FLIGHT_TOUCH_TESTS
  bool probe=false;
#endif
  Aircraft plane{};
  Center center{};
};
struct Lookup {
  char callsign[10]{},hex[9]{};
  Route route{};
  uint32_t arrived=0;
};
Lookup recent[12];
int nextRoute=0;
uint32_t lastLookup=0;

// Only the main loop owns the displayed snapshot. The worker receives the
// other buffer and publishes a result through a queue after all writes finish.
Traffic* buffers=nullptr;
Traffic* spare=nullptr;
struct Result {
  Weather weather{};
  bool weatherTest=false;
  const char* error=nullptr;
  Lookup lookup{};
  Picture* image=nullptr;
#if FLIGHT_TOUCH_TESTS
  workshop::MediaResult media{};
#endif
};
QueueHandle_t jobs, results;
bool busy, discardResult;
int setupAirport=-1;
bool setupPaired=false;
void networkTask(void*) {
  for (;;) {
    Job job;
    if (xQueueReceive(jobs,&job,portMAX_DELAY)==pdTRUE) {
      Result result;
      if (*job.station) {
        result.weather=fetchWeather(job.station);
        result.weatherTest=job.weatherTest;
      } else if (job.destination) result.error=fetchFeed(job.center,*job.destination);
#if FLIGHT_TOUCH_TESTS
      else if (job.probe) result.media=workshop::probeServices();
#endif
      else {
        strcpy(result.lookup.hex,job.plane.hex);
        if (job.image) {
          result.image=job.image;
          fetchPhoto(job.plane,*job.image->data);
        } else {
          strcpy(result.lookup.callsign,job.plane.callsign);
          fetchRoute(job.plane,result.lookup.route);
        }
      }
      xQueueSend(results,&result,portMAX_DELAY);
    }
  }
}

void publish() {
  Traffic* previous = spare == buffers ? &buffers[1] : &buffers[0];
  ui.update(*spare);
  if (ui.replay) ui.replay->observe(ui);

  spare = previous;
  if (ui.book) {
    bool alert=ui.book->observe(ui);
    if (configured) journal::tick(*ui.book,ui.options.retention,ui.now);
    if (alert && ui.options.sound && !ui.demo && ui.page!=Page::Intro && !chirp(ui.options.volume))
      ui.announce("Speaker unavailable");
    if (ui.logStart>=ui.book->listSize(ui.logTab)) ui.logStart=0;
    if (ui.albumStart && ui.albumStart>=albumRows(*ui.book,ui.albumTab,ui.albumStart)) ui.albumStart=0;
  }
  needsDraw = true;
}

#if FLIGHT_RESISTIVE
const char* touchStatus() {
  if (!panelReady) return "XPT2046=FAIL";
  return Resistive::touchSeen() ? "XPT2046=TOUCHED" : "XPT2046=READY";
}

Action pollTouch() {
  if (!panelReady) return Action::None;
  uint8_t data[6];
  Resistive::read(data);
  return touch.report(data,ui,sizeof data);
}
#else
const char* touchStatus() {
  return panelReady ? "GT911=OK" : "GT911=FAIL";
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
#endif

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
  connection.joining(millis());
  ui.status = "Joining Wi-Fi";
}

void receive(uint32_t now) {
  Result r;
  if (!busy || xQueueReceive(results,&r,0)!=pdTRUE) return;
  busy = false;
#if FLIGHT_TOUCH_TESTS
  if (r.media.complete) {
    discardResult=false;
    workshop::reportMedia(r.media);
    return;
  }
#endif
  if (r.weather.state!=Weather::Idle) {
#if FLIGHT_TOUCH_TESTS
    if (r.weatherTest) workshop::reportWeather(r.weather,ui.utc);
#endif
    if (!r.weatherTest && !discardResult && !strcmp(ui.weather.station,r.weather.station)) {
      if (r.weather.observed || !ui.weather.observed) ui.weather=r.weather;
      else ui.weather.state=r.weather.state;
      ui.weather.checked=now;
      needsDraw=true;
    }
    discardResult=false;
    return;
  }
  if (discardResult) {
    discardResult=false;
    // Never publish the old location. Feed errors still impose backoff,
    // including rate limits received while the user changed airports.
    if (!r.error) return;
  }
  if (r.image) {
    strcpy(r.image->hex,r.lookup.hex);
    r.image->arrived=now;
    needsDraw=true;
    return;
  }
  if (r.lookup.callsign[0]) {
    r.lookup.arrived=now;
    recent[nextRoute]=r.lookup;
    nextRoute=(nextRoute+1)%12;
    needsDraw=true;
    return;
  }
  connection.report(now,r.error);
  health.report(!r.error);
  if (r.error) {
    ui.status = r.error;
    Serial.printf("[feed] %s retry=%lus\n",r.error,(unsigned long)connection.retryMs()/1000);
  } else {
    publish();
    ui.status = nullptr;
    Serial.printf("[feed] adsb.fi OK aircraft=%d\n",ui.traffic->count);
  }
  needsDraw = true;
}

// Cache misses too, so leaving a card open cannot hammer either service.
// All slots are main-loop owned. An image slot has no published key while
// the network task is writing its pixel and JPEG buffers.
const Lookup* routeFor(const Aircraft& a,uint32_t now) {
  for (const auto& e:recent)
    if (*e.hex && !strcmp(e.hex,a.hex) && !strcmp(e.callsign,a.callsign) &&
        now-e.arrived<900000) return &e;
  return nullptr;
}

const Picture* imageFor(const Aircraft& a,uint32_t now) {
  for (const auto& e:pictures)
    if (*e.hex && !strcmp(e.hex,a.hex) && now-e.arrived<900000) return &e;
  return nullptr;
}

void requestExtras(const Aircraft& a,uint32_t now,bool wantPhoto,bool photoOnly=false) {
  if (busy || now-lastLookup<5000) return;
  Job job;
  job.plane=a;
  if (photoOnly || !routeEligible(a) || routeFor(a,now)) {
    if (!wantPhoto || !photoEligible(a) || imageFor(a,now)) return;
    // A phone lookup must not overwrite the image open on the touchscreen.
    if (ui.page==Page::Photo && ui.photo && ui.photo==pictures[nextPicture].data)
      nextPicture=(nextPicture+1)%3;
    auto& slot=pictures[nextPicture];
    if (!slot.data) {
      void* memory=ps_malloc(sizeof(Photo));
      if (!memory) { lastLookup=now; return; }
      slot.data=new(memory) Photo;
    }
    if (ui.photo==slot.data) ui.photo=nullptr;
    slot.hex[0]=0;
    job.image=&slot;
    nextPicture=(nextPicture+1)%3;
  }
  if (xQueueSend(jobs,&job,0)==pdTRUE) { busy=true; lastLookup=now; }
}

void refreshDetails(uint32_t now) {
  if (ui.status || !connection.hasFeed()) return;
  if (ui.page==Page::Detail && !ui.history && !ui.lost) {
    const auto& a=ui.detail;
    const auto detail=lookupDetails(a,false);
    ui.photo=detail.photo;
    if (detail.route) {
      ui.route=*detail.route;
      snprintf(ui.routeLabel,sizeof ui.routeLabel,"%s  >  %s",ui.route.from,ui.route.to);
    } else {
      if (*ui.route.from) ui.route=Route{};
      strcpy(ui.routeLabel,detail.pending?"":"Unavailable");
    }
    requestExtras(a,now,ui.detailTab==0);
  }
  if (ui.page==Page::Exhibit && !ui.albumTab && *ui.detail.hex) {
    const auto* hit=imageFor(ui.detail,now);
    ui.photo=hit && hit->data->validSize()?hit->data:nullptr;
    requestExtras(ui.detail,now,true,true);
  }
  if (!*phoneHex) return;
  if (!portal::liveOpen() || now-phoneAt>=12000) { *phoneHex=0; return; }
  if (const auto* a=visibleAircraft(ui,phoneHex)) requestExtras(*a,now,true);
}

// Run on demand, behind traffic, with a global delay even when changing airports.
void requestWeather(uint32_t now) {
  static uint32_t last=0;
  if (busy) return;
  Job job;
#if FLIGHT_TOUCH_TESTS
  if (*workshop::weatherId) {
    strcpy(job.station,"CYUL");
    job.weatherTest=true;
  }
#endif
  if (!job.weatherTest) {
    if (ui.page!=Page::AirportInfo || ui.sleeping || (last && now-last<15000)) return;
    int id=trackedAirport(ui);
    if (id<0) return;
    const char* icao=airports::get(id).icao;
    if (!weatherStation(icao)) return;
    const auto& w=ui.weather;
    const uint32_t delayMs=w.state==Weather::Error?120000:900000;
    if (w.checked && now-w.checked<delayMs && !strcmp(w.station,icao)) return;
    strcpy(job.station,icao);
  }
  if (xQueueSend(jobs,&job,0)==pdTRUE) {
    busy=true;
    last=now;
    if (!job.weatherTest) {
      if (strcmp(ui.weather.station,job.station)) ui.weather={};
      strcpy(ui.weather.station,job.station);
      ui.weather.state=Weather::Loading;
      needsDraw=true;
    }
  }
}

void live(uint32_t now) {
  auto before=ui.sync.state;
  auto step=connection.tick(now,WiFi.status()==WL_CONNECTED,ui.clockReady,busy,ui.sync);
  if (before!=ui.sync.state) needsDraw=true;
  if (step.expired) ui.clear();
  if (step.expired || ui.status!=step.status) needsDraw=true;
  ui.status=step.status;
  ui.age=step.age;
  if (step.rejoin) WiFi.begin(settings.ssid,settings.password);
  else if (step.reconnect) WiFi.reconnect();
  if (step.sync) {
    esp_sntp_set_time_sync_notification_cb(timeConfirmed);
    configTime(0,0,"pool.ntp.org","time.cloudflare.com","time.google.com");
    ui.sync.intervalMs=esp_sntp_get_sync_interval();
  }
  if (!step.ready) return;
  if (!jobs) { ui.status="Worker unavailable"; return; }
  Job job;
  job.destination=spare;
  job.center=ui.origin;
  if (step.fetch && xQueueSend(jobs,&job,0)==pdTRUE) busy=true;
#if FLIGHT_TOUCH_TESTS
  if (!busy && *workshop::mediaId) {
    job.destination=nullptr;
    job.probe=true;
    if (xQueueSend(jobs,&job,0)==pdTRUE) busy=true;
  }
#endif
  requestWeather(now);
  refreshDetails(now);
}

void display(uint32_t now) {
  if (ui.page==Page::Intro) ++introFrames;
  if (ui.page==Page::Setup) {
    const char* wait = setupFailed ? "Could not start Wi-Fi" : "Starting setup...";
    ui.setupCancelOnly=!setupOpen;
    drawSetup(pixels,setupOpen ? portal::name() : nullptr,setupOpen ? portal::password() : wait,
              int((portal::remaining(now)+999)/1000),ui);
  } else draw(pixels,ui);
  lcd.draw16bitRGBBitmap(0,0,pixels,width,height);
  ++frames;
  lastDraw = now;
  needsDraw = false;
}

void cancelSetup() {
  if (setupOpen || setupFailed) portal::end();
  setupOpen=setupFailed=false;
  ui.setupLan=ui.setupLink=ui.setupSaved=ui.directIP=false;
  ui.liveIP="";
  ui.page=Page::Radar;
  needsDraw=true;
}

void relocate(Center center,const char* name,uint32_t now) {
  if (!*name || !ui.setStation(center,name)) return;
  // The worker may still own a buffer from the previous tracking location.
  discardResult=busy;
  for (auto& entry:recent) entry=Lookup{};
  for (auto& entry:pictures) entry.hex[0]=0;
  ui.photo=nullptr;
  *phoneHex=0;
  connection.relocate(now);
}

void applyDashboard() {
  Settings next;
  Options options;
  airports::AirportLists lists;
  if (!portal::takeSettings(next,options,lists)) return;
  bool starsChanged=memcmp(&lists.favorites,&ui.airportLists.favorites,sizeof lists.favorites)!=0;
  ui.airportLists=lists;
  bool moved=next.center.lat!=settings.center.lat || next.center.lon!=settings.center.lon ||
             strcmp(next.label,settings.label);
  bool watchChanged=strcmp(options.watch,ui.options.watch)!=0;
  settings=next;
  ui.homeCenter=settings.center;
  if (ui.options.zoom!=options.zoom || ui.options.autoZoom!=options.autoZoom) {
    ui.home();
    ui.preciseNM=ui.zoomFrom=0;
    ui.fitZoom=options.zoom;
  }
  ui.options=options;
  if (ui.book) {
    strcpy(ui.book->watch,options.watch);
    if (appliedRetention!=options.retention) {
      appliedRetention=options.retention;
      journal::tick(*ui.book,appliedRetention,ui.now);
      ui.logStart=ui.collectionStart=0;
    }
  }
  ui.filter();
  if (moved) relocate(settings.center,settings.label,millis());
  ui.setupSaved=true;
  needsDraw=true;
  if (moved || watchChanged || starsChanged) confirmChange();
}

void diagnostics() {
  health.sample(millis(),ESP.getFreeHeap());
  Serial.printf("[tracker] v%s build=%s %s self=%s frames=%lu taps=%lu mode=%s visible=%d heap=%lu min=%lu psram=%lu journal=%s uptime=%lu\n",
                version,build,touchStatus(),checksPassed?"PASS":"FAIL",
                (unsigned long)frames,(unsigned long)taps,
                ui.page==Page::Setup?"setup":ui.demo?"demo":ui.status?ui.status:"live",
                ui.count(),(unsigned long)ESP.getFreeHeap(),(unsigned long)ESP.getMinFreeHeap(),
                (unsigned long)ESP.getFreePsram(),journal::mode(),(unsigned long)millis()/1000);
  if (configured && health.hours) {
    Serial.printf("[health] hours=%lu noFeedHours=%lu good=%lu failed=%lu peakHeapDelta=%ld\n",
                  (unsigned long)health.hours,(unsigned long)health.quietHours,
                  (unsigned long)health.ok,(unsigned long)health.failed,(long)health.drift());
  }
}
} // namespace

Extras lookupDetails(const Aircraft& a,bool request) {
  uint32_t now=ui.now;
  if (request) {
    strcpy(phoneHex,a.hex);
    phoneAt=now;
  }
  const auto* hit=routeFor(a,now);
  const auto* pic=imageFor(a,now);
  return {hit && *hit->route.from?&hit->route:nullptr,
          pic && pic->data->size?pic->data:nullptr,
          !hit && routeEligible(a)};
}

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
  // Keep both 64-plane scans in PSRAM so TLS and Wi-Fi retain internal RAM.
  if (void* memory=ps_malloc(2*sizeof(Traffic))) {
    buffers=new(memory) Traffic[2];
    spare=&buffers[1];
    pixels=static_cast<uint16_t*>(ps_malloc(width*height*sizeof(uint16_t)));
  }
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
  loadOptions(ui.options);
#if FLIGHT_RESISTIVE
  panelReady = Resistive::begin(lcd,backlight,ui.options.french);
#else
  panelReady = beginGT();
#endif
  checksPassed = selfCheck();
  spare->count = 0;
  Serial.printf("[boot] Flight Tracker %s build=%s NV3041A=480x272 %s PSRAM=%lu\n",
                version,build,touchStatus(),(unsigned long)ESP.getPsramSize());
  Serial.printf("[check] parser + touch reports + framebuffer %s\n",checksPassed?"PASS":"FAIL");
  Serial.printf("[boot] %d offline map regions, USB updates\n",mapRegionCount());
  configured = loadSettings(settings);
  loadAirportLists(ui.airportLists);
  appliedRetention=ui.options.retention;
  loadBook();
  if (void* mem=ps_malloc(sizeof(Replay))) ui.replay=new(mem) Replay;
  ui.origin=ui.homeCenter=settings.center;
  ui.demo = !configured;
  ui.label = ui.homeLabel = settings.label;
  if (configured) {
    restoreStation(settings,ui);
    // Seed Recent from the actual station after an upgrade. A custom
    // location with an airport-like label is not an airport visit.
    ui.airportLists.remember(ui.label,ui.origin.lat,ui.origin.lon);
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
  ui.startIntro(millis());
  introAudio(ui.now);
  display(ui.now);
  pwm=ledcAttach(backlight,5000,8);
  light();
  diagnostics();
}

void tick() {
  if (!pixels) { Serial.println("[boot] Check LCD and PSRAM profile"); delay(3000); return; }
  if (portal::closing()) {
    if (portal::replySent()) {
      if (portal::onLan()) cancelSetup();
      else {
        if (configured && ui.book) journal::flush(*ui.book);
        ESP.restart();
      }
    }
    delay(3);
    return;
  }
  uint32_t now=millis();
  const auto stamp=syncEpoch.exchange(0);
  if (stamp && ui.sync.confirm(now,stamp)) needsDraw=true;
  time_t timeNow=time(nullptr);
  ui.clockReady=ui.sync.lastUtc && timeNow>=1577836800LL && timeNow<=UINT32_MAX;
  ui.utc=ui.clockReady ? uint32_t(timeNow) : 0;
  if (ui.phoneRequest() && (!portal::liveOpen() || WiFi.status()!=WL_CONNECTED)) ui.liveLeft=0;
  if (ui.advance(now)) needsDraw=true;
  receive(now);
  if (now-lastTouch>=10) {
    lastTouch=now;
    Action action=pollTouch();
    if (action!=Action::None) { ++taps; needsDraw=true; }
    if (action==Action::Confirm) {
      // Save Watch changes and enabling confirmation sounds before feedback.
      optionsDirty=true;
      if (flushOptions()) confirmChange();
    }
    if (action==Action::Save || action==Action::Preview) {
      if (configured && ui.book && appliedRetention!=ui.options.retention) {
        appliedRetention=ui.options.retention;
        journal::tick(*ui.book,appliedRetention,now);
        ui.logStart=ui.collectionStart=0;
      }
      optionsDirty=true;
      changedAt=now;
      if (action==Action::Preview && !chirp(ui.options.volume)) ui.announce("Speaker unavailable");
    }
    if (action==Action::Favorite) {
      saveFavorites();
      ui.logStart=0;
    }
    if (action==Action::AirportFavorite) {
      if (saveAirportLists(ui.airportLists)) confirmChange();
      else ui.announce(ui.options.french?"Favoris non enregistrés":"Airport favorites not saved");
    }
    if (action==Action::TrackAirport || action==Action::TrackHome) {
      Center center=settings.center;
      const char* name=settings.label;
      if (action==Action::TrackAirport) {
        auto a=airports::get(ui.picker.choice);
        center={a.lat,a.lon};
        name=a.code();
      }
      bool changed=center.lat!=ui.origin.lat || center.lon!=ui.origin.lon || strcmp(name,ui.label);
      bool saved=name[0] && saveStation(settings,action==Action::TrackHome?"":name);
      char previous[5];
      strcpy(previous,ui.airportLists.recent.codes[0]);
      relocate(center,name,now);
      bool visited=strcmp(previous,ui.airportLists.recent.codes[0])!=0;
      if (!saved) ui.announce(ui.options.french?"Aéroport non enregistré":"Airport not saved");
      else if (visited && !saveAirportLists(ui.airportLists))
        ui.announce(ui.options.french?"Liste non enregistrée":"Recent airports not saved");
      else if (changed) confirmChange();
    } else if (action==Action::StartLive) {
      if (portal::liveOpen() || portal::startLive(ui)) {
        ui.liveIP=portal::liveHost();
        ui.directIP=!portal::named();
        ui.page=Page::Live;
      } else ui.announce(ui.options.french?"Connecter le Wi-Fi":"Connect to Wi-Fi first");
    } else if (action==Action::StopLive) {
      portal::stopLive();
    } else if (action==Action::Configure) {
      portal::stopLive();
      ui.liveLeft=0;
      flushOptions();
      setupAirport=ui.page==Page::AirportConfirm ? ui.picker.choice:-1;
      ui.setupLan=configured && WiFi.status()==WL_CONNECTED;
      ui.setupLink=ui.directIP=false;
      ui.page=Page::Setup;
      setupStart=now;
      display(now);
    } else if (action==Action::ChangeWiFi) {
      cancelSetup();
      ui.page=Page::Setup;
      setupStart=now=millis();
    } else if (action==Action::Cancel) {
      cancelSetup();
      now=millis();
    }
  }
  introAudio(now);
  if (optionsDirty && now-changedAt>=1200) flushOptions();
  if (ui.page==Page::Setup) {
    if ((ui.setupLan || !busy) && !setupOpen && !setupFailed) {
      setupPaired=false;
      setupOpen=portal::begin(settings,ui.options,setupAirport,ui.setupLan,ui.airportLists);
      ui.directIP=!portal::named();
      ui.liveIP=portal::name();
      setupFailed=!setupOpen;
      needsDraw=true;
      setupStart=now=millis();
    }
    if (ui.setupLan) {
      live(now);
      journal::poll();
    }
    if (setupOpen) {
      if (portal::tick()) applyDashboard();
      if (portal::closing()) return;
    }
    if (setupOpen && !ui.setupLan && !setupPaired && WiFi.softAPgetStationNum()) {
      setupPaired=ui.setupLink=true;
      needsDraw=true;
    }
    if (setupOpen ? !portal::remaining(millis()) : now-setupStart>=web::SetupSession::duration) {
      cancelSetup();
      now=millis();
    }
  } else if (ui.demo) {
    if (now-lastDemo>=500) {
      makeDemo(*spare,now);
      publish();
      lastDemo=now;
    }
  } else {
    live(now);
    const auto before=ui.page;
    portal::tickLive(ui);
    if (before!=ui.page) needsDraw=true;
    ui.liveLeft=portal::liveSeconds();
    if ((ui.page==Page::Live || ui.phoneRequest()) && !ui.liveLeft) {
      ui.page=Page::Radar;
      ui.announce(ui.options.french?"Partage terminé":"Sharing ended");
      needsDraw=true;
    }
    journal::poll();
    ui.storage=journal::ready();
  }
  bool moving=ui.page==Page::Full || ui.page==Page::Radar;
  uint32_t period=moving && !ui.demo && !ui.status && ui.options.estimate && ui.count() ? 95:1000;
  if (ui.page==Page::Intro) period=33;
  if (!ui.sleeping && (needsDraw || now-lastDraw>=period)) display(now);
  light();
#if FLIGHT_TOUCH_TESTS
  if (ui.page!=Page::Setup) workshop::tick(build,panelReady,checksPassed,ui);
  if (millis()-now>=1000) needsDraw=true;
#endif
  if (now-lastLog>=5000) { diagnostics(); lastLog=now; }
  delay(3);
}
} // namespace tracker
