// Adapted from The Last Outpost Workshop's Traffic Jam. See docs/TOUCH-LICENSES.md.
#include "Tracker.h"
#if FLIGHT_RESISTIVE
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Preferences.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include "ResistiveTouch.h"

namespace Resistive {
namespace {
constexpr int TouchCS=38, SdCS=10;
constexpr uint32_t PollMs=5;
constexpr char Key[]="xpt-cal1";
SPIClass bus(HSPI); // SPI2 is already in use by the QSPI LCD.
XPT2046_Touchscreen panel(TouchCS); // Poll without a PENIRQ interrupt.
Input input;
bool seen=false;

bool sample() {
    const TS_Point p=panel.getPoint();
    return input.finger.sample({p.x,p.y},p.z);
}

// Startup only. A timeout or a bad set of targets keeps the previous map.
bool waitFor(bool pressed) {
    const uint32_t start=millis();
    int stable=0;
    while (millis()-start<12000) {
        delay(PollMs);
        if (sample()==pressed) {
            if (++stable>=(pressed?6:12)) return true;
        } else stable=0;
    }
    return false;
}

constexpr uint16_t Navy=0x0084, Mint=0x5ff9;
// The built-in startup font only supports ASCII.
void message(Arduino_GFX& lcd,bool french,const char* en,const char* fr) {
    lcd.fillScreen(Navy);
    lcd.setTextColor(Mint);
    lcd.setTextSize(3);
    lcd.setCursor(50,82);
    lcd.print(french ? "Calibrage tactile" : "Touch calibration");
    lcd.setTextColor(0xffff);
    lcd.setTextSize(2);
    lcd.setCursor(50,133);
    lcd.print(french ? fr : en);
}

bool target(Arduino_GFX& lcd,bool french,int step,Pair t,Pair& raw) {
    lcd.fillScreen(Navy);
    lcd.setTextSize(2);
    lcd.setTextColor(Mint);
    lcd.setCursor(54,38);
    lcd.print(french ? "Calibrage   " : "Calibration   ");
    lcd.print(step);
    lcd.print(" / 5");
    lcd.setTextColor(0xffff);
    lcd.setCursor(54,76);
    lcd.print(french ? "Appuyez puis relachez la cible" : "Press the target, then release");
    lcd.drawCircle(t.x,t.y,17,Mint);
    lcd.fillCircle(t.x,t.y,6,0xffff);
    if (!waitFor(true)) return false;
    raw=input.finger.point;
    Serial.printf("[touch] target=%d raw=%d,%d\n",step,raw.x,raw.y);
    lcd.fillCircle(t.x,t.y,17,Mint);
    return waitFor(false);
}

bool calibrate(Arduino_GFX& lcd,Preferences& settings,bool writable,bool french) {
    message(lcd,french,"Lift your finger to begin","Levez le doigt pour commencer");
    if (!waitFor(false)) return false;
    Pair raw[4];
    for (int i=0;i<4;++i)
        if (!target(lcd,french,i+1,Targets[i],raw[i])) return false;
    // Verify an independent point before replacing a working calibration.
    Calibration next;
    Pair check;
    constexpr Pair center{240,136};
    if (!next.fit(raw) || !target(lcd,french,5,center,check) || !next.matches(check,center))
        return false;
    input.calibration=next;
    const bool saved=writable && settings.putBytes(Key,&next,sizeof next)==sizeof next;
    if (saved) message(lcd,french,"Calibration saved","Calibrage sauvegarde");
    else message(lcd,french,"Calibrated for this session","Calibrage pour cette session");
    Serial.println(saved ? "[touch] calibration saved" : "[touch] calibration not saved");
    return true;
}
} // namespace

bool begin(Arduino_GFX& lcd,int backlight,bool french) {
    // The SD slot shares the SPI wires. Never select it during a touch read.
    pinMode(SdCS,OUTPUT);
    digitalWrite(SdCS,HIGH);
    pinMode(TouchCS,OUTPUT);
    digitalWrite(TouchCS,HIGH);
    if (!bus.begin(12,13,11) || !panel.begin(bus)) return false;
    panel.setRotation(1);
    auto &calibration=input.calibration;
    Preferences settings;
    const bool writable=settings.begin("flight-touch",false);
    if (writable && settings.isKey(Key) &&
        settings.getBytesLength(Key)==sizeof(Calibration)) {
        Calibration stored;
        if (settings.getBytes(Key,&stored,sizeof(stored))==sizeof(stored) && stored.valid())
            calibration=stored;
    }
    Serial.printf("[touch] XPT2046 HSPI CS=38 x=%d..%d y=%d..%d swap=%u\n",
                  calibration.left,calibration.right,calibration.top,calibration.bottom,
                  unsigned(calibration.swapped));
    // Hold the screen through reset to calibrate. Normal startup takes two polls.
    sample();
    delay(PollMs);
    const uint32_t start=millis();
    while (sample()) {
        if (millis()-start>=700) {
            digitalWrite(backlight,HIGH);
            if (!calibrate(lcd,settings,writable,french)) {
                message(lcd,french,"Cancelled. No changes.","Annulation. Aucun changement.");
                Serial.println("[touch] calibration cancelled");
            }
            delay(1100);
            digitalWrite(backlight,LOW);
            input.waitForLift=true;
            break;
        }
        delay(PollMs);
    }
    settings.end();
    return true;
}

// Only the input task polls the SPI controller once startup has finished.
void read(uint8_t *report) {
    const TS_Point p=panel.getPoint();
    input.sample({p.x,p.y},p.z,report);
    if (report[0]==0x81) seen=true;
}
bool touchSeen() { return seen; }
} // namespace Resistive
#endif
