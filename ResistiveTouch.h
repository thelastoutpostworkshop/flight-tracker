#pragma once
// Adapted from The Last Outpost Workshop's Traffic Jam. See docs/TOUCH-LICENSES.md.
#include <stdint.h>

class Arduino_GFX;
namespace Resistive {
bool begin(Arduino_GFX& lcd,int backlight,bool french);
bool touchSeen();
void read(uint8_t *report);

struct Pair { int16_t x, y; };

inline int delta(int a,int b) { return a>b ? a-b : b-a; }
constexpr Pair Targets[]={{24,24},{455,24},{455,247},{24,247}};

// XPT2046_Touchscreen rotation 1. Default values are the measurements
// from ChassaB's JC4827W543R. Calibration stores ADC values at the edges.
struct Calibration {
    int16_t left=3775, right=300, top=3880, bottom=255;
    uint16_t swapped=1;

    static bool usable(int a,int b) {
        // Inset target measurements may extrapolate just past the ADC rails.
        return a>=-512 && a<=4607 && b>=-512 && b<=4607 && delta(a,b)>=2000;
    }
    bool valid() const {
        return swapped<=1 && usable(left,right) && usable(top,bottom);
    }
    static int16_t pixel(int value,int start,int end,int last) {
        int n=(value-start)*last;
        int d=end-start;
        if (d<0) { n=-n; d=-d; }
        if (n<=0 || !d) return 0;
        if (n>=last*d) return last;
        return (n+d/2)/d;
    }
    Pair map(Pair p) const {
        return {pixel(swapped?p.y:p.x,left,right,479),
                pixel(swapped?p.x:p.y,top,bottom,271)};
    }
    bool matches(Pair raw,Pair target) const {
        const Pair hit=map(raw);
        return delta(hit.x,target.x)<=16 && delta(hit.y,target.y)<=16;
    }
    bool fit(const Pair (&corners)[4]) {
        Calibration next;
        next.swapped=delta(corners[1].y,corners[0].y)>delta(corners[1].x,corners[0].x);
        Pair p[4];
        for (int i=0;i<4;++i)
            p[i]=next.swapped ? Pair{corners[i].y,corners[i].x} : corners[i];
        const int l=(p[0].x+p[3].x)/2, r=(p[1].x+p[2].x)/2;
        const int t=(p[0].y+p[1].y)/2, b=(p[2].y+p[3].y)/2;
        const int dx=(r-l)*Targets[0].x/(Targets[1].x-Targets[0].x);
        const int dy=(b-t)*Targets[0].y/(Targets[2].y-Targets[0].y);
        next.left=l-dx;
        next.right=r+dx;
        next.top=t-dy;
        next.bottom=b+dy;
        if (!next.valid()) return false;
        for (int i=0;i<4;++i)
            if (!next.matches(corners[i],Targets[i])) return false;
        *this=next;
        return true;
    }
};

// The library already filters a burst of ADC conversions. Across polls,
// confirm the first contact, median-filter drags and bridge a single miss.
struct Contact {
    Pair point{};
    bool sample(Pair raw,int pressure) {
        if (pressure<400 || raw.x<64 || raw.x>4031 || raw.y<64 || raw.y>4031) {
            if (!down || missed) { down=false; pending=false; }
            missed=true;
            return down;
        }
        missed=false;
        if (!down) {
            if (pending && delta(last.x,raw.x)<=120 && delta(last.y,raw.y)<=120) {
                point={int16_t((last.x+raw.x)/2),int16_t((last.y+raw.y)/2)};
                down=true;
            }
            pending=true;
        } else {
            point={median(prev.x,last.x,raw.x),median(prev.y,last.y,raw.y)};
        }
        prev=last;
        last=raw;
        return down;
    }
private:
    Pair prev{},last{};
    bool down=false,pending=false,missed=false;
    static int16_t median(int a,int b,int c) {
        if (a>b) { int tmp=a; a=b; b=tmp; }
        return c<a ? a : c>b ? b : c;
    }
};

// Convert a filtered contact into the same six-byte report consumed by
// Touch::report on the capacitive model. An explicit release ends a gesture.
struct Input {
    Contact finger;
    Calibration calibration;
    bool waitForLift=false;

    void sample(Pair raw,int pressure,uint8_t *report) {
        const bool pressed=finger.sample(raw,pressure);
        // A new contact needs two samples. Do not mistake the first
        // pending sample for a release after the calibration screen.
        if (!pressed && pressure<400) waitForLift=false;
        const bool emit=pressed && !waitForLift;
        const auto hit=emit ? calibration.map(finger.point) : Pair{};
        report[0]=emit?0x81:0x80;
        report[1]=0;
        report[2]=uint8_t(hit.x);
        report[3]=uint8_t(hit.x>>8);
        report[4]=uint8_t(hit.y);
        report[5]=uint8_t(hit.y>>8);
    }
};
} // namespace Resistive
