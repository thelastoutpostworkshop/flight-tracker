#include "../Feed.h"
#include "../Screen.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

using namespace tracker;
void testFeed();

namespace {
Aircraft contact(unsigned id, double lat, double lon = 0, float seen = 0) {
  Aircraft a;
  std::snprintf(a.hex, sizeof a.hex, "%06X", id);
  a.lat = lat;
  a.lon = lon;
  a.seen = seen;
  return a;
}

void geometry() {
  Traffic t;
  t.add(contact(1, 0, -179.9), {0, 179.9});
  assert(t.count == 1 && std::abs(t.planes[0].east - 12.008) < .01);
  assert(std::abs(t.planes[0].north) < .01);
  t.add(contact(2, .1), {});
  assert(t.planes[0].north > 6 && t.planes[0].distance < 6.01);
  t.add(contact(3, NAN), {});
  t.add(contact(4, 0, 181), {});
  t.add(contact(5, 1), {});
  assert(t.count == 2 && t.visible(10) == 1);
  t.add(contact(1, .03, 0, 45), {}); // Older reports cannot displace newer ones.
  assert(t.count == 2 && t.find("000001") == 1);
  t.add(contact(6, .4, 0, 5), {});
  t.add(contact(6, .01, 0, 1), {});
  assert(t.count == 3 && t.find("000006") == 0);
  assert(!std::strcmp(t.planes[0].callsign, "000006"));

  Traffic crowded;
  for (int i = 100; i > 0; --i) crowded.add(contact(i, i / 200.), {});
  assert(crowded.count == maxPlanes);
  for (int i = 0; i < maxPlanes; ++i)
    assert(crowded.planes[i].lat == (i + 1) / 200.);
}

void controls() {
  Traffic first, next, empty;
  first.add(contact(1, .1), {});
  first.add(contact(2, 0, .2), {});
  View v;
  v.update(first);
  int x, y;
  v.position(1, x, y);
  assert(y == radarY && x > radarX);
  assert(v.tap(x, y) == Action::Repaint && v.selected == 1);
  next.add(contact(1, .1), {});
  next.add(contact(2, 0, .05), {});
  v.update(next);
  assert(v.selected == 0 && v.traffic->planes[0].lon == .05);
  assert(v.tap(270, 203) == Action::Repaint && v.selected == 1);
  assert(v.tap(440, 203) == Action::Repaint && v.selected == 0);
  v.tap(270, 203);
  v.update(empty);
  assert(v.selected == 0 && v.count() == 0 && v.tap(x, y) == Action::None);

  Traffic demo;
  makeDemo(demo, 0);
  v.update(demo);
  assert(v.count() == 8 && v.range() == 25);
  assert(v.tap(170, 249) == Action::Repaint && v.page == Page::Flights);
  assert(v.tap(415, 202) == Action::Repaint && v.pageStart == 4);
  assert(v.tap(415, 202) == Action::None);
  v.tap(80, 202);
  assert(v.pageStart == 0);
  v.tap(415, 202);
  v.tap(80, rowTop + rowHeight + 5);
  assert(v.selected == 5 && v.page == Page::Radar);

  Touch touch;
  uint8_t b[] = {0x81, 0, 44, 1, 249, 0}; // x = 300, range control
  assert(touch.report(b, v) == Action::Repaint && v.range() == 50 && v.count() == 10);
  assert(touch.report(b, v) == Action::None && v.range() == 50);
  b[0] = 0;
  assert(touch.report(b, v) == Action::None && touch.held);
  b[0] = 0x80;
  assert(touch.report(b, v) == Action::None && !touch.held);
  b[0] = 0x81;
  assert(touch.report(b, v) == Action::Repaint && v.range() == 10 && v.selected == 0);
  assert(v.tap(480, 260) == Action::None && v.tap(400, 272) == Action::None);
  assert(v.tap(400, 260) == Action::Configure);
  v.page = Page::Setup;
  assert(v.tap(410, 155) == Action::None && v.tap(210, 246) == Action::Cancel);
}

// Use the firmware's actual RGB565 draw path. Guard a complete row on both sides.
void render(const std::string& dir, const char* name, const View& v) {
  constexpr int count = width * height;
  static uint16_t buffer[count + 2 * width];
  std::fill_n(buffer, count + 2 * width, 0xbeef);
  auto* frame = buffer + width;
  if (v.page == Page::Setup) drawSetup(frame, "Flight-TEST", "EXAMPLE23456", 240);
  else draw(frame, v);
  for (int i = 0; i < width; ++i)
    assert(buffer[i] == 0xbeef && frame[count+i] == 0xbeef);
  assert(std::count(frame, frame+count, frame[0]) < count * 9 / 10);
  std::ofstream out(dir + "/" + name + ".rgb", std::ios::binary);
  for (int i = 0; i < count; ++i) {
    const uint16_t p = frame[i];
    out.put(char((p >> 11) * 255 / 31));
    out.put(char(((p >> 5) & 63) * 255 / 63));
    out.put(char((p & 31) * 255 / 31));
  }
  assert(out.good());
}
} // namespace

int main(int argc, char** argv) {
  assert(argc == 2 || argc == 3);
  testFeed();
  geometry();
  controls();
  Traffic t;
  View v;
  render(argv[1], "empty", v);
  makeDemo(t, 0);
  v.demo = true;
  v.update(t);
  render(argv[1], "radar", v);
  v.page = Page::Flights;
  render(argv[1], "flights", v);
  v.page = Page::Setup;
  render(argv[1], "setup", v);
  std::puts("PASS: parser, distances, capacity, selection, touch, pagination and rendering");
  if (argc == 3) {
    std::ifstream file(argv[2], std::ios::binary);
    assert(file);
    std::string body(std::istreambuf_iterator<char>(file), {});
    Traffic live;
    const char* error = parseFeed(body.data(), body.size(), {45.4706, -73.7408}, live);
    if (error) { std::fprintf(stderr, "Feed error: %s\n", error); return 1; }
    View current;
    current.update(live);
    render(argv[1], "live", current);
    std::printf("PASS: YUL live feed, %zu bytes, %d within 25 NM, %d within 50 NM\n",
                body.size(), current.count(), live.count);
  }
}
