#include "Tracker.h"
#include "Feed.h"
#include "Portal.h"
#include "Screen.h"

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_app_desc.h>
#include <time.h>

namespace tracker {
namespace {
constexpr char version[] = "0.1.0";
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
char build[13]{};

// Only the main loop owns the displayed snapshot. The worker receives the
// other buffer and publishes a result through a queue after all writes finish.
Traffic buffers[2];
Traffic* spare = &buffers[1];
struct Result { const char* error; };
QueueHandle_t jobs, results;
bool busy;
void networkTask(void*) {
  for (;;) {
    Traffic* destination = nullptr;
    if (xQueueReceive(jobs, &destination, portMAX_DELAY) == pdTRUE) {
      Result result{fetchFeed(settings.center,*destination)};
      xQueueSend(results,&result,portMAX_DELAY);
    }
  }
}

void publish() {
  Traffic* previous = spare == buffers ? &buffers[1] : &buffers[0];
  ui.update(*spare);
  spare = previous;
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
  uint8_t data[6];
  if (!panelReady || !readGT(GT911_POINT_INFO,data,sizeof data) || !(data[0]&0x80))
    return Action::None;
  Wire.beginTransmission(GT911_ADDR1);
  Wire.write(highByte(GT911_POINT_INFO));
  Wire.write(lowByte(GT911_POINT_INFO));
  Wire.write(uint8_t(0));
  if (Wire.endTransmission()) return Action::None;
  return touch.report(data,ui);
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

void live(uint32_t now) {
  if (haveFeed) {
    ui.age = (now-lastFeed)/1000;
    if (ui.age >= 90) {
      // A network outage must never turn a last-known position into live traffic.
      haveFeed = false;
      ui.traffic = nullptr;
      ui.selected = ui.pageStart = 0;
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
  if (!busy && now-lastAttempt>=retryMs && xQueueSend(jobs,&spare,0)==pdTRUE) {
    busy = true;
    if (!haveFeed) ui.status = "Loading flights";
  }
}

void display(uint32_t now) {
  if (ui.page==Page::Setup) {
    const char* wait = setupFailed ? "Could not start Wi-Fi" : "Starting setup...";
    drawSetup(pixels,setupOpen ? portal::name() : nullptr,setupOpen ? portal::password() : wait,
              int((setupMs-(now-setupStart)+999)/1000));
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
  Serial.setTxTimeoutMs(1);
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
  panelReady = beginGT();
  checksPassed = selfCheck();
  spare->count = 0;
  Serial.printf("[boot] Flight Tracker %s build=%s NV3041A=480x272 GT911=%s PSRAM=%lu\n",
                version,build,panelReady?"OK":"FAIL",(unsigned long)ESP.getPsramSize());
  Serial.printf("[check] parser + touch reports + framebuffer %s\n",checksPassed?"PASS":"FAIL");
  configured = loadSettings(settings);
  ui.demo = !configured;
  ui.label = settings.label;
  if (configured) {
    jobs = xQueueCreate(1,sizeof(Traffic*));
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
  digitalWrite(backlight,HIGH);
  diagnostics();
}

void tick() {
  if (!pixels) { Serial.println("[boot] Check LCD and PSRAM profile"); delay(3000); return; }
  // Once NVS has been updated, even a last-second Cancel must restart.
  if (portal::restarting()) {
    if (portal::tick()) ESP.restart();
    delay(3);
    return;
  }
  uint32_t now = millis();
  receive(now);
  if (now-lastTouch>=10) {
    lastTouch = now;
    Action action = pollTouch();
    if (action!=Action::None) { ++taps; needsDraw = true; }
    if (action==Action::Configure) {
      ui.page = Page::Setup;
      setupStart = now;
      display(now);
    } else if (action==Action::Cancel) {
      cancelSetup();
      now = millis();
    }
  }
  if (ui.page==Page::Setup) {
    // Never change the radio mode underneath an in-flight TLS request.
    if (!busy && !setupOpen && !setupFailed) {
      setupOpen = portal::begin(settings);
      setupFailed = !setupOpen;
      needsDraw = true;
      setupStart = now = millis();
    }
    if (setupOpen) {
      portal::tick();
      if (portal::restarting()) return;
    }
    if (now-setupStart >= setupMs) { cancelSetup(); now = millis(); }
  } else if (ui.demo) {
    if (now-lastDemo>=500) {
      makeDemo(*spare,now);
      publish();
      lastDemo = now;
    }
  } else live(now);
  if (needsDraw || now-lastDraw>=1000) display(now);
  if (now-lastLog >= 5000) { diagnostics(); lastLog = now; }
  delay(3);
}
} // namespace tracker
