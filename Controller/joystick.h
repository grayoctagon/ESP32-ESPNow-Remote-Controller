#pragma once
#include <Arduino.h>
#include "config.h"
#include "settings.h"
#include "protocol.h"

struct Joystick {
  uint16_t x=2048,y=2048;
  uint16_t navCenterX=2048,navCenterY=2048;
  bool pressed=false, click=false, sampled=false;
  bool stableDown=false,lastRawDown=false,buttonEnabled=false;
  uint32_t rawChanged=0,lastSample=0;
  static uint16_t readAxis(uint8_t pin) {
    uint32_t total=0; for(int i=0;i<4;++i) total+=analogRead(pin); return total/4;
  }
  void begin() {
    pinMode(cfg::PIN_X,INPUT); pinMode(cfg::PIN_Y,INPUT); pinMode(cfg::PIN_BUTTON,INPUT_PULLUP);
    analogReadResolution(12);
    analogSetPinAttenuation(cfg::PIN_X,ADC_11db); analogSetPinAttenuation(cfg::PIN_Y,ADC_11db);
    uint32_t a=0,b=0;
    for(int i=0;i<16;++i) { a+=readAxis(cfg::PIN_X); b+=readAxis(cfg::PIN_Y); delay(2); }
    x=navCenterX=a/16; y=navCenterY=b/16; sampled=true;
    stableDown=lastRawDown=digitalRead(cfg::PIN_BUTTON)==LOW;
    rawChanged=lastSample=millis(); pressed=stableDown;
    // Require a debounced release even when booting with button held.
    buttonEnabled=false;
  }
  void update(uint32_t now) {
    click=false; sampled=false;
    if (rc::elapsed(now,lastSample)>=cfg::JOYSTICK_SAMPLE_MS) {
      lastSample=now; x=readAxis(cfg::PIN_X); y=readAxis(cfg::PIN_Y); sampled=true;
    }
    bool down=digitalRead(cfg::PIN_BUTTON)==LOW;
    if (down!=lastRawDown) { lastRawDown=down; rawChanged=now; }
    if (rc::elapsed(now,rawChanged)>=cfg::BUTTON_DEBOUNCE_MS) {
      if (stableDown!=down) { stableDown=down; if (down && buttonEnabled) click=true; }
      if (!down) buttonEnabled=true;
    }
    pressed=stableDown;
  }
  static int axisNorm(uint16_t v,uint16_t lo,uint16_t mid,uint16_t hi) {
    int delta=int(v)-int(mid); int span=delta>=0?int(hi)-mid:int(mid)-lo;
    if (span<1) return 0;
    return constrain(delta*1000/span,-1000,1000);
  }
  int nx(const Calibration &c) const { return axisNorm(x,c.minX,c.centerX,c.maxX); }
  int ny(const Calibration &c) const { return axisNorm(y,c.minY,c.centerY,c.maxY); }
  bool neutral(const Settings &s) const {
    return calibrationValid(s.cal) && abs(nx(s.cal))<=int(s.deadzonePct)*10 && abs(ny(s.cal))<=int(s.deadzonePct)*10;
  }
  int menuX(const Calibration &c) const { return calibrationValid(c)?nx(c):constrain((int(x)-int(navCenterX))*4,-1000,1000); }
  int menuY(const Calibration &c) const { return calibrationValid(c)?ny(c):constrain((int(y)-int(navCenterY))*4,-1000,1000); }
};
