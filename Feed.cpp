#include "Feed.h"

#include <ArduinoJson.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#endif

namespace tracker {
namespace {
constexpr size_t MAX_RESPONSE = 512 * 1024;

// ArduinoJson accepts a stream of consecutive documents. Keep the cursor
// so a second document or trailing error page cannot pass as a valid feed.
struct BodyReader {
  const char* pos;
  const char* end;
  int read() { return pos == end ? -1 : static_cast<unsigned char>(*pos++); }
};

template <size_t N>
void copyLabel(char (&dest)[N], const char* text) {
  size_t n = 0;
  if (text) {
    while (*text == ' ') ++text;
    while (*text && n < N - 1) {
      char c = *text++;
      if (c < ' ' || c > '~') continue;
      dest[n++] = (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
    }
    while (n && dest[n - 1] == ' ') --n;
  }
  dest[n] = '\0';
}

double number(JsonVariantConst value, double fallback = NAN) {
  if (!value.is<double>()) return fallback;
  double n = value.as<double>();
  return std::isfinite(n) ? n : fallback;
}

float reading(JsonVariantConst field,double low,double high) {
  double n=number(field);
  return n>=low && n<=high ? float(n):NAN;
}

void equipment(JsonObjectConst report,Aircraft& a) {
  const char* owner=report["ownOp"];
  if (owner) {
    size_t n=0;
    while (*owner && n<sizeof a.owner-1) {
      unsigned char c=*owner++;
      if (c>=32 && c<127 && (c!=' ' || (n && a.owner[n-1]!=' '))) a.owner[n++]=c;
    }
    while (n && a.owner[n-1]==' ') --n;
    a.owner[n]=0;
  }
  auto field=report["year"];
  int year=field.is<int>() ? field.as<int>() : 0;
  if (const char* s=field.as<const char*>(); s && strlen(s)==4 && strspn(s,"0123456789")==4)
    year=atoi(s);
  if (year>=1903 && year<=2100) a.year=year;
  const char* sq=report["squawk"];
  if (sq && strlen(sq)==4 && strspn(sq,"01234567")==4) strcpy(a.squawk,sq);
  copyLabel(a.emergency,report["emergency"]);
  copyLabel(a.source,report["type"]);
  a.geometric=reading(report["alt_geom"],-2000,100000);
  a.selectedAltitude=reading(report["nav_altitude_mcp"],-2000,100000);
  if (!std::isfinite(a.selectedAltitude)) a.selectedAltitude=reading(report["nav_altitude_fms"],-2000,100000);
  a.heading=reading(report["true_heading"],0,360);
  a.magHeading=reading(report["mag_heading"],0,360);
  a.selectedHeading=reading(report["nav_heading"],0,360);
  a.ias=reading(report["ias"],0,3000);
  a.tas=reading(report["tas"],0,5000);
  a.mach=reading(report["mach"],0,10);
  a.roll=reading(report["roll"],-180,180);
  a.windDir=reading(report["wd"],0,360);
  a.windSpeed=reading(report["ws"],0,500);
  a.oat=reading(report["oat"],-120,70);
  a.rssi=reading(report["rssi"],-200,0);
  a.qnh=reading(report["nav_qnh"],800,1100);
}

void addReport(JsonObjectConst report, Center center, Traffic& out) {
  if (report["ground"] == true || report["alt_baro"] == "ground") return;
  const char* hex = report["hex"];
  if (!hex) return;
  const char* digits = hex + (*hex == '~' ? 1 : 0);
  if (std::strlen(digits) != 6 || std::strspn(digits, "0123456789abcdefABCDEF") != 6) return;

  Aircraft a;
  a.lat = number(report["lat"]);
  a.lon = number(report["lon"]);
  if (!(std::abs(a.lat) <= 90 && std::abs(a.lon) <= 180)) return;
  a.seen = number(report["seen_pos"], number(report["seen"], 0));
  if (a.seen < 0 || a.seen > 60) return;
  copyLabel(a.hex, hex);
  copyLabel(a.callsign, report["flight"]);
  copyLabel(a.registration, report["r"]);
  copyLabel(a.type, report["t"]);
  copyLabel(a.description, report["desc"]);
  a.altitude = number(report["alt_baro"], number(report["alt_geom"]));
  a.speed = number(report["gs"]);
  a.track = number(report["track"]);
  a.rate = number(report["baro_rate"], number(report["geom_rate"]));
  if (a.speed < 0 || a.speed > 5000) a.speed = NAN;
  if (a.track < 0 || a.track >= 360) a.track = NAN;
  if (a.altitude < -2000 || a.altitude > 150000) a.altitude = NAN;
  if (std::abs(a.rate) > 100000) a.rate = NAN;
  equipment(report,a);
  out.add(a, center);
}

#ifdef ARDUINO_ARCH_ESP32
constexpr uint32_t PSRAM_CAPS = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

struct PsramAllocator : ArduinoJson::Allocator {
  void* allocate(size_t n) override { return heap_caps_malloc(n, PSRAM_CAPS); }
  void deallocate(void* ptr) override { heap_caps_free(ptr); }
  void* reallocate(void* ptr, size_t n) override { return heap_caps_realloc(ptr, n, PSRAM_CAPS); }
};

// The IDF client decodes HTTP chunk framing. Check both the advertised size
// and the actual byte count so unknown-length responses are bounded too.
const char* download(esp_http_client_handle_t client, char* body, size_t& used) {
  esp_http_client_set_header(client, "Accept", "application/json");
  esp_http_client_set_header(client, "Accept-Encoding", "identity");
  if (esp_http_client_open(client, 0) != ESP_OK) return "HTTPS failed";
  const int64_t expected = esp_http_client_fetch_headers(client);
  if (expected < 0) return "No HTTP response";
  const int status = esp_http_client_get_status_code(client);
  if (status == 429) return "Feed rate limited";
  if (status == 403 || status == 401) return "Feed access denied";
  if (status != 200) return "Feed HTTP error";
  if (expected > int64_t(MAX_RESPONSE)) return "Feed too large";
  const uint32_t start = millis();
  while (true) {
    if (millis() - start > 15000) return "Feed timed out";
    size_t room = MAX_RESPONSE + 1 - used;
    const int n = esp_http_client_read(client, body + used, room < 2048 ? int(room) : 2048);
    if (n < 0) return "Feed read failed";
    used += n;
    if (used > MAX_RESPONSE) return "Feed too large";
    if (!n || (expected > 0 && used == size_t(expected))) break;
  }
  if (!esp_http_client_is_complete_data_received(client) ||
      (expected > 0 && used != size_t(expected))) return "Incomplete feed";
  return nullptr;
}
#endif
}  // namespace

const char* parseFeed(const char* json, size_t length, Center center, Traffic& out) {
  if (!json || !length) return "Empty feed";
  if (length > MAX_RESPONSE) return "Feed too large";
#ifdef ARDUINO_ARCH_ESP32
  PsramAllocator psram;
  JsonDocument doc(&psram), filter(&psram);
#else
  JsonDocument doc, filter;
#endif
  JsonObject wanted = filter["ac"][0].to<JsonObject>();
  for (const char* key : {"hex", "flight", "r", "t", "desc", "lat", "lon", "seen_pos", "seen",
                          "alt_baro", "alt_geom", "ground", "gs", "track", "baro_rate", "geom_rate",
                          "ownOp","year","squawk","emergency","type","nav_altitude_mcp","nav_altitude_fms",
                          "true_heading","mag_heading","nav_heading","ias","tas","mach","roll","wd","ws",
                          "oat","rssi","nav_qnh"})
    wanted[key] = true;
  if (filter.overflowed()) return "Low memory";
  BodyReader input{json, json + length};
  auto error = deserializeJson(doc, input, DeserializationOption::Filter(filter));
  if (error == DeserializationError::NoMemory) return "Low memory";
  if (error == DeserializationError::IncompleteInput) return "Incomplete feed";
  if (error) return "Invalid feed JSON";
  while (input.pos != input.end) {
    char c = *input.pos++;
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return "Invalid feed JSON";
  }
  JsonArrayConst reports = doc["ac"].as<JsonArrayConst>();
  if (reports.isNull()) return "Missing aircraft list";
  out.count = 0;
  for (JsonVariantConst item : reports) {
    if (!item.is<JsonObjectConst>()) return "Bad aircraft list";
    addReport(item.as<JsonObjectConst>(), center, out);
  }
  return nullptr;
}

#ifdef ARDUINO_ARCH_ESP32
const char* fetchFeed(Center center, Traffic& out) {
  // adsb.fi public v3 radius query, distance in nautical miles.
  char url[112];
  snprintf(url, sizeof(url), "https://opendata.adsb.fi/api/v3/lat/%.5f/lon/%.5f/dist/50",
           center.lat, center.lon);
  esp_http_client_config_t config{};
  config.url = url;
  config.user_agent = "FlightTracker/1.2 (ESP32-S3)";
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.disable_auto_redirect = true;
  config.timeout_ms = 7000;
  config.buffer_size = 2048;
  auto client = esp_http_client_init(&config);
  if (!client) return "HTTPS init failed";
  char* body = static_cast<char*>(heap_caps_malloc(MAX_RESPONSE + 1, PSRAM_CAPS));
  size_t length = 0;
  const char* error = body ? download(client, body, length) : "Low memory";
  esp_http_client_cleanup(client);
  if (!error) error = parseFeed(body, length, center, out);
  heap_caps_free(body);
  return error;
}
#endif
}  // namespace tracker
