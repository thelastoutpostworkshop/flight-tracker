// Include the driver here to reset its volatile state between simulated boots.
// Only the fake Preferences data survives a reset.
#include "../../ResistiveTouch.cpp"

using namespace fixture;

static void boot(Run mode) {
  Resistive::input=Resistive::Input{};
  Resistive::seen=false;
  contact={};
  run=mode;
  step=0;
  now=0;
  sdHigh=csHigh=light=false;
  Arduino_GFX lcd;
  assert(Resistive::begin(lcd,1,mode==Run::Timeout)==busOK);
  assert(!light && !Resistive::touchSeen());
}

int main() {
  busOK=false;
  boot(Run::Idle);
  busOK=true;
  boot(Run::Idle);
  assert(!writes && !step && now<50);

  boot(Run::Calibrate);
  assert(writes==1 && step==5 && Resistive::input.waitForLift);
  const auto& active=Resistive::input.calibration;
  const auto saved=active;
  assert(saved.left==310 && saved.right==3663 && saved.swapped==0);
  assert(saved.top==390 && saved.bottom==3642);
  const Run restarts[]={Run::Idle,Run::Timeout,Run::MissCenter};
  for (Run mode:restarts) {
    boot(mode);
    assert(!std::memcmp(&saved,&active,sizeof saved) && writes==1);
    if (mode==Run::Timeout) assert(step==1 && now>=12000);
    if (mode==Run::MissCenter) assert(step==5);
  }

  uint8_t report[6];
  Resistive::read(report);
  assert(!Resistive::input.waitForLift && report[0]==0x80);
  contact={1010,990,750};
  Resistive::read(report);
  assert(!Resistive::touchSeen());
  Resistive::read(report);
  assert(Resistive::touchSeen() && report[0]==0x81 && report[2]==100 && report[4]==50);

  std::memset(stored,0,length);
  boot(Run::Idle);
  assert(active.swapped==1 && active.valid());
  writable=false;
  boot(Run::Calibrate);
  assert(step==5 && writes==1 && active.swapped==0);
  puts("PASS: resistive startup, calibration, restart, timeout, bad center and storage failure");
}
