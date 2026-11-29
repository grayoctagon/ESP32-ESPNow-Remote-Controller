#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct Calibration {
  uint16_t minX=0, centerX=2048, maxX=4095;
  uint16_t minY=0, centerY=2048, maxY=4095;
  bool valid=false;
};
inline bool axisValid(uint16_t lo,uint16_t mid,uint16_t hi) {
  return hi<=4095 && lo<mid && mid<hi && mid-lo>=150 && hi-mid>=150;
}
inline bool calibrationValid(const Calibration &c) {
  return c.valid && axisValid(c.minX,c.centerX,c.maxX) && axisValid(c.minY,c.centerY,c.maxY);
}
struct Settings {
  uint16_t txHz=15, heartbeatMs=1000, idleSec=30, countdownSec=8;
  uint16_t deadzonePct=3, displayHz=10, contrastPct=50;
  bool autoSleep=true;
  Calibration cal{};
};
namespace store {
static Preferences prefs;
static bool available=false;
inline bool inRange(uint16_t n,uint16_t lo,uint16_t hi) { return n>=lo && n<=hi; }
inline uint16_t get(const char *key,uint16_t def,uint16_t lo,uint16_t hi) {
  uint16_t n=prefs.getUShort(key,def); return inRange(n,lo,hi)?n:def;
}
inline bool load(Settings &s) {
  available=prefs.begin("rc-v1",false);
  if (!available) return false;
  s.txHz=get("tx",15,5,30); s.heartbeatMs=get("hb",1000,250,2000);
  s.idleSec=get("idle",30,5,600); s.countdownSec=get("countdown",8,1,60);
  s.deadzonePct=get("deadzone",3,1,15); s.displayHz=get("display",10,2,15);
  s.contrastPct=get("contrast",50,5,100); s.autoSleep=prefs.getBool("autosleep",true);
  // Single fixed-size blob, to avoid a half-written calibration across resets.
  uint16_t raw[7]{};
  if (prefs.getBytesLength("cal")==sizeof(raw) && prefs.getBytes("cal",raw,sizeof(raw))==sizeof(raw) && raw[0]==1) {
    Calibration c; c.minX=raw[1]; c.centerX=raw[2]; c.maxX=raw[3]; c.minY=raw[4]; c.centerY=raw[5]; c.maxY=raw[6]; c.valid=true;
    if (calibrationValid(c)) s.cal=c;
  }
  return true;
}
inline bool saveValue(const char *key,uint16_t v) { return available && prefs.putUShort(key,v)==sizeof(v); }
inline bool saveAuto(bool b) { return available && prefs.putBool("autosleep",b)==1; }
inline bool saveCalibration(const Calibration &c) {
  if (!available || !calibrationValid(c)) return false;
  uint16_t raw[7]={1,c.minX,c.centerX,c.maxX,c.minY,c.centerY,c.maxY};
  return prefs.putBytes("cal",raw,sizeof(raw))==sizeof(raw);
}
}
