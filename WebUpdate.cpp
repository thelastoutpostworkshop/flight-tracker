#include "WebUpdate.h"
#include "WebGuard.h"
#include "Portal.h"
#include <Arduino.h>
#include <Update.h>
#include <WebServer.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

namespace tracker::portal {
namespace {
WebServer* http;
const char* csrf;
uint8_t* image;
size_t length, received, written;
uint32_t started, touched;
int percent = -1;
const char* fault;
bool accepting;

void clear(const char* message) {
  if (Update.isRunning()) Update.abort();
  free(image);
  image = nullptr;
  accepting = false;
  length = received = written = 0;
  percent = -1;
  fault = message;
}

bool localRequest() {
  String host = http->hostHeader();
  return (host=="192.168.4.1" || host=="192.168.4.1:80") && !restarting();
}

int number(const String& text) {
  if (text.isEmpty() || text.length()>7 || strspn(text.c_str(),"0123456789")!=text.length()) return -1;
  return text.toInt();
}

// Requests are short so the main loop can redraw and handle touch in between.
// Abort the staged upload on any size mismatch or interrupted data transfer.
void startChunk() {
  accepting = false;
  if (!localRequest() || http->header("X-Session")!=csrf || percent>=50 ||
      http->header("Content-Type")!="application/octet-stream") return;
  const int offset = number(http->header("X-Offset"));
  const int size = number(http->header("X-Size"));
  const int chunk = http->clientContentLength();
  if (!ota::available() || !web::acceptsLength(size,web::slotSize) || offset<0 ||
      chunk<=0 || chunk>int(web::chunkSize) || offset+chunk>size) {
    return clear("Wrong image size");
  }
  if (offset==0) {
    clear(nullptr);
    image = static_cast<uint8_t*>(ps_malloc(size));
    if (!image) return clear("Low PSRAM");
    length = size;
    percent = 0;
    started = millis();
  }
  if (!image || received!=size_t(offset) || length!=size_t(size)) return clear("Chunk out of order");
  touched = millis();
  accepting = true;
}

void upload() {
  if (!http->hasRaw()) { accepting = false; return; }
  HTTPRaw& data = http->raw();
  if (data.status==RAW_START) { startChunk(); return; }
  if (!accepting) return;
  if (data.status==RAW_ABORTED) return clear("Upload interrupted");
  if (data.status==RAW_WRITE) {
    if (data.currentSize>length-received) return clear("Wrong image size");
    memcpy(image+received,data.buf,data.currentSize);
    received += data.currentSize;
    percent = int(49*received/length);
  }
}

void note(int code, const String& s) {
  http->sendHeader("Cache-Control","no-store");
  http->send(code,"text/plain; charset=utf-8",s);
}

void finishChunk() {
  if (!localRequest() || !http->hasRaw() || http->header("X-Session")!=csrf || percent>=50)
    return note(403,"Reopen setup.");
  if (!accepting) return note(400,fault ? fault : "Invalid upload.");
  accepting = false;
  if (!web::header(image,received)) clear("Not an S3 app");
  else if (received==length) {
    // Validate the entire application's esptool SHA-256 footer in PSRAM
    // before starting any write to flash.
    uint8_t digest[32];
    if (!web::application(image,length)) clear("Wrong app or layout");
    else if (mbedtls_sha256(image,length-32,digest,0) || memcmp(digest,image+length-32,32))
      clear("Damaged app file");
    else if (!Update.begin(length,U_FLASH)) clear("OTA unavailable");
    else percent=50;
  }
  if (fault) return note(400,fault);
  note(200,"OK");
}

void report() {
  const String host=http->hostHeader();
  if ((host!="192.168.4.1" && host!="192.168.4.1:80") || http->header("X-Session")!=csrf)
    return note(403,"Reopen setup.");
  if (fault || percent<0) return note(400,fault ? fault : "No active update.");
  note(200,String(percent));
}
} // namespace

int progress() { return percent; }
const char* error() { return fault; }

namespace ota {
bool available() {
  auto* next = esp_ota_get_next_update_partition(nullptr);
  auto* current = esp_ota_get_running_partition();
  return next && current && next->address!=current->address &&
         next->size==web::slotSize && current->size==web::slotSize;
}

void routes(WebServer& server, const char* session) {
  http = &server;
  csrf = session;
  static const char* headers[] = {"Content-Type","X-Session","X-Offset","X-Size"};
  server.collectHeaders(headers,4);
  server.on("/update",HTTP_POST,finishChunk,upload);
  server.on("/progress",HTTP_GET,report);
}

bool advance() {
  if (percent<0 || percent==100) return false;
  if (percent<50) {
    if (millis()-touched>20000 || millis()-started>180000) clear("Upload expired");
    return false;
  }
  const size_t chunk = std::min<size_t>(32768,length-written);
  if (Update.write(image+written,chunk)!=chunk) { clear("OTA write failed"); return false; }
  written += chunk;
  percent = 50 + int(49*written/length);
  if (written!=length) return false;
  if (!Update.end()) { clear("OTA check failed"); return false; }
  clear(nullptr);
  percent = 100;
  return true;
}

void close() { clear(nullptr); }
} // namespace ota
} // namespace tracker::portal
