#include <Arduino.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include "config.h"
#include "radio.h"
#include "settings.h"
#include "joystick.h"
#include "link_stats.h"
#include "display.h"
#include "menu.h"

enum Mode : uint8_t { CONTROL_MODE, MENU_MODE, CAL_CENTER, CAL_RANGE, COUNTDOWN_MODE, SLEEP_PREP };
Mode mode=CONTROL_MODE;
Settings settings;
Joystick stick;
LinkStats stats;
menu::State menus;
Calibration candidate;
uint32_t session=0,nextSeq=1,armFloor=1;
uint32_t lastActivity=0,countdownStart=0,neutralSince=0,nextControlUs=0,lastHeartbeat=0,lastStop=0;
uint32_t lastDisplay=0,lastSerial=0,lastAck=0,lastDriveAck=0,latestAckSeq=0,sleepStart=0;
bool neutralTracking=false,neutralStable=false,armed=false,motion=false,haveAck=false,haveLatestAck=false;
bool rssiValid=false,saveError=false,calError=false,sleepError=false;
bool calPress=false; uint32_t calPressAt=0;
int8_t rssi=0;
uint8_t stopsPending=0;
uint16_t batteryMv=0; bool batteryValid=false;

bool linked(uint32_t now) {
  return haveAck && rc::elapsed(now,lastAck)<=uint32_t(settings.heartbeatMs)*3+cfg::ACK_GRACE_MS;
}
void requestStops() { stopsPending=cfg::STOP_REPEATS; lastStop=millis()-cfg::STOP_REPEAT_MS; }
void invalidateArm() { armed=false; motion=false; armFloor=nextSeq; neutralTracking=false; neutralStable=false; }
void safeTransition() { invalidateArm(); requestStops(); }
void updateNeutral(uint32_t now) {
  if(!stick.neutral(settings) || stick.pressed) { neutralTracking=false; neutralStable=false; return; }
  if(!neutralTracking) { neutralSince=now; neutralTracking=true; }
  neutralStable=rc::elapsed(now,neutralSince)>=cfg::NEUTRAL_DWELL_MS;
}
bool canOfferNeutral() {
  return mode==CONTROL_MODE && oled::ok && !sleepError && neutralStable && calibrationValid(settings.cal);
}
bool transmit(rc::Type type,uint16_t flags,uint32_t now) {
  rc::Packet p=rc::make(type,session,nextSeq,now); p.flags=flags; p.x=stick.x; p.y=stick.y;
  if(!radio::send(p)) return false;
  ++nextSeq; stats.sent(p,now); return true;
}
void receivePackets(uint32_t now) {
  radio::Received r;
  while(radio::receive(r)) {
    const rc::Packet &p=r.p;
    if(p.session!=session || (p.type!=rc::ACK && p.type!=rc::TELEMETRY)) continue;
    if(p.type==rc::TELEMETRY) {
      // Telemetry is informational only: never updates ACK freshness or arming.
      batteryValid=p.flags&rc::BATTERY_VALID; batteryMv=p.batteryMv; continue;
    }
    LinkStats::Entry e;
    if(!stats.acknowledge(p.ackSeq,now,cfg::ACK_GRACE_MS,e)) continue;
    if(haveLatestAck && !rc::newer(p.ackSeq,latestAckSeq)) continue;
    haveLatestAck=haveAck=true; latestAckSeq=p.ackSeq; lastAck=now;
    rssiValid=p.flags&rc::RSSI_VALID; if(rssiValid) rssi=p.rssi;
    if(mode!=CONTROL_MODE || (p.ackSeq!=armFloor && !rc::newer(p.ackSeq,armFloor))) continue;
    bool accepted=(p.flags&rc::RX_ACCEPTED)!=0, rxReady=(p.flags&rc::RX_READY)!=0;
    if(e.type==rc::CONTROL) {
      if(motion && accepted && rxReady && (p.flags&rc::RX_ACTIVE)) lastDriveAck=now;
      else if(motion) safeTransition();
    } else if(e.flags&rc::NEUTRAL_READY) {
      if(accepted && rxReady && canOfferNeutral()) armed=true;
      else if(!rxReady && armed) safeTransition();
    }
  }
}
void startMenu(uint32_t now) { safeTransition(); mode=MENU_MODE; menus.enter(); saveError=false; lastActivity=now; }
void backToControl(uint32_t now) { safeTransition(); mode=CONTROL_MODE; lastActivity=now; }
void beginCalibration() { safeTransition(); mode=CAL_CENTER; calError=false; calPress=false; candidate=Calibration{}; }
void captureCenter() {
  candidate.centerX=stick.x; candidate.centerY=stick.y;
  candidate.minX=candidate.maxX=stick.x; candidate.minY=candidate.maxY=stick.y;
  mode=CAL_RANGE; calError=false;
}
void updateCalibration() {
  candidate.minX=min(candidate.minX,stick.x); candidate.maxX=max(candidate.maxX,stick.x);
  candidate.minY=min(candidate.minY,stick.y); candidate.maxY=max(candidate.maxY,stick.y);
}
void finishCalibration() {
  candidate.valid=true;
  if(!calibrationValid(candidate)) { calError=true; mode=CAL_CENTER; return; }
  if(!store::saveCalibration(candidate)) { saveError=true; mode=MENU_MODE; menus.enter(); return; }
  settings.cal=candidate; mode=MENU_MODE; menus.enter(); saveError=false; calError=false;
}
void updateMode(uint32_t now) {
  if(mode==MENU_MODE) {
    int action=menus.update(stick,settings,now,saveError);
    if(action==menu::BACK) backToControl(now);
    else if(action==menu::CAL) beginCalibration();
    return;
  }
  if(mode==CAL_CENTER || mode==CAL_RANGE) {
    if(mode==CAL_RANGE && stick.sampled) updateCalibration();
    if(stick.click) { calPress=true; calPressAt=now; }
    if(calPress && stick.pressed && rc::elapsed(now,calPressAt)>=1200) {
      calPress=false; mode=MENU_MODE; menus.enter(); return;
    }
    if(calPress && !stick.pressed) {
      calPress=false; if(mode==CAL_CENTER) captureCenter(); else finishCalibration();
    }
    return;
  }
  if(mode==SLEEP_PREP) {
    if(stick.click || stick.pressed || !stick.neutral(settings)) backToControl(now);
    return;
  }
  if(stick.click) { startMenu(now); return; }
  if(!stick.neutral(settings) || stick.pressed) {
    lastActivity=now;
    if(mode==COUNTDOWN_MODE) backToControl(now);
    return;
  }
  if(mode==CONTROL_MODE && settings.autoSleep && oled::ok && !sleepError && !motion &&
      rc::elapsed(now,lastActivity)>=uint32_t(settings.idleSec)*1000) {
    safeTransition(); mode=COUNTDOWN_MODE; countdownStart=now;
  } else if(mode==COUNTDOWN_MODE && rc::elapsed(now,countdownStart)>=uint32_t(settings.countdownSec)*1000) {
    safeTransition(); mode=SLEEP_PREP; sleepStart=now;
  }
}
void serviceRadio(uint32_t now) {
  if(!radio::ready) return;
  if(armed && !linked(now)) safeTransition();
  if(motion && rc::elapsed(now,lastDriveAck)>=cfg::DRIVE_ACK_TIMEOUT_MS) safeTransition();
  bool wantsMotion=mode==CONTROL_MODE && armed && linked(now) && oled::ok && calibrationValid(settings.cal)
      && !stick.neutral(settings) && !stick.pressed && !sleepError;
  if(motion && !wantsMotion) { safeTransition(); wantsMotion=false; }
  // STOP always has priority. No CONTROL while any of its copies remain.
  if(stopsPending) {
    if(rc::elapsed(now,lastStop)>=cfg::STOP_REPEAT_MS && radio::available()) {
      if(transmit(rc::STOP,canOfferNeutral()?rc::NEUTRAL_READY:0,now)) {
        --stopsPending; lastStop=lastHeartbeat=now;
      }
    }
    return;
  }
  if(mode==SLEEP_PREP) return;
  if(wantsMotion) {
    if(!motion) { motion=true; lastDriveAck=now; nextControlUs=micros(); }
    uint32_t us=micros(), period=1000000u/settings.txHz;
    if(int32_t(us-nextControlUs)>=0 && radio::available()) {
      if(transmit(rc::CONTROL,0,now)) {
        nextControlUs+=period;
        if(int32_t(us-nextControlUs)>=0) nextControlUs=us+period; // skip missed slots
      }
    }
    return;
  }
  // If we have not armed yet, offer a neutral handshake promptly rather than
  // waiting for the full idle heartbeat period. Otherwise only heartbeat.
  uint32_t interval=canOfferNeutral() && !armed?250:settings.heartbeatMs;
  if(rc::elapsed(now,lastHeartbeat)>=interval && radio::available()) {
    if(transmit(rc::HEARTBEAT,canOfferNeutral()?rc::NEUTRAL_READY:0,now)) lastHeartbeat=now;
  }
}
void serviceSleep(uint32_t now) {
  if(mode!=SLEEP_PREP) return;
  // Give STOP frames time to leave; never wait forever for an unreachable peer.
  if(rc::elapsed(now,sleepStart)<150 || (stopsPending && rc::elapsed(now,sleepStart)<400)) return;
  if(stick.pressed || digitalRead(cfg::PIN_BUTTON)==LOW || !stick.neutral(settings)) { backToControl(now); return; }
  if(esp_deep_sleep_enable_gpio_wakeup(1ULL<<cfg::PIN_BUTTON,ESP_GPIO_WAKEUP_GPIO_LOW)!=ESP_OK) {
    sleepError=true; Serial.println("Deep sleep wakeup configuration failed; reset to retry"); backToControl(now); return;
  }
  oled::off(); radio::shutdown();
  Serial.println("Deep sleep; click joystick to wake"); Serial.flush();
  esp_deep_sleep_start();
}
void drawControl(uint32_t now) {
  char b[32];
  const char *status=!radio::ready?"RADIO CONFIG":sleepError?"SLEEP ERROR":!calibrationValid(settings.cal)?"CALIBRATE FIRST":!linked(now)?"LINK LOST":!armed?"CENTER TO ARM":motion?"LINK OK / DRIVE":"LINK OK / IDLE";
  oled::title(status);
  snprintf(b,sizeof(b),"X:%4u Y:%4u",unsigned(stick.x),unsigned(stick.y)); oled::line(0,14,b);
  LinkStats::Result ls=stats.result(now,cfg::ACK_GRACE_MS,cfg::LOSS_WINDOW_MS);
  if(ls.sent) snprintf(b,sizeof(b),"Loss:%u.%u%%",ls.lost*1000/ls.sent/10,ls.lost*1000/ls.sent%10);
  else snprintf(b,sizeof(b),"Loss: --"); oled::line(0,25,b);
  if(rssiValid && linked(now)) snprintf(b,sizeof(b),"RSSI:%ddBm",int(rssi)); else snprintf(b,sizeof(b),"RSSI: --"); oled::line(0,36,b);
  if(motion) snprintf(b,sizeof(b),"%uHz TX",unsigned(settings.txHz));
  else snprintf(b,sizeof(b),"HB:%ums",unsigned((canOfferNeutral() && !armed)?250:settings.heartbeatMs));
  oled::line(0,47,b);
  if(batteryValid && linked(now)) { snprintf(b,sizeof(b),"RX:%umV",unsigned(batteryMv)); oled::line(0,56,b); }
  else if(!radio::ready) oled::line(0,56,radio::error);
  else oled::line(0,56,"Click: menu");
  // Small position indicator; normalized for display, raw values on the wire.
  oled::d.drawRect(97,25,31,30,SSD1306_WHITE); oled::d.drawFastHLine(98,39,29,SSD1306_WHITE); oled::d.drawFastVLine(112,26,28,SSD1306_WHITE);
  int x=112+stick.menuX(settings.cal)*13/1000, y=39+stick.menuY(settings.cal)*12/1000;
  oled::d.fillCircle(x,y,2,SSD1306_WHITE);
}
void drawScreen(uint32_t now) {
  if(!oled::ok || rc::elapsed(now,lastDisplay)*uint64_t(settings.displayHz)<1000) return;
  lastDisplay=now; oled::clear(); char b[32];
  switch(mode) {
    case CONTROL_MODE: drawControl(now); break;
    case MENU_MODE: menus.draw(settings,saveError); break;
    case CAL_CENTER:
      oled::title(calError?"RANGE TOO SMALL":"CAL 1/2: CENTER"); oled::line(0,15,"Release joystick");
      snprintf(b,sizeof(b),"X:%u Y:%u",unsigned(stick.x),unsigned(stick.y)); oled::line(0,30,b); oled::line(0,44,"Click to capture"); oled::line(0,54,"Hold to cancel"); break;
    case CAL_RANGE:
      oled::title("CAL 2/2: RANGE"); oled::line(0,14,"Move all directions");
      snprintf(b,sizeof(b),"X %u-%u",unsigned(candidate.minX),unsigned(candidate.maxX)); oled::line(0,27,b);
      snprintf(b,sizeof(b),"Y %u-%u",unsigned(candidate.minY),unsigned(candidate.maxY)); oled::line(0,38,b); oled::line(0,47,"Center, click save"); oled::line(0,56,"Hold to cancel"); break;
    case COUNTDOWN_MODE: {
      uint32_t total=uint32_t(settings.countdownSec)*1000, passed=rc::elapsed(now,countdownStart);
      uint32_t remaining=passed>=total?0:(total-passed+999)/1000;
      oled::title("Going idle in"); oled::d.setTextSize(3); snprintf(b,sizeof(b),"%lus",(unsigned long)remaining); oled::line(30,22,b);
      oled::d.setTextSize(1); oled::line(0,54,"Move stick to cancel"); break;
    }
    case SLEEP_PREP: oled::title("Going to sleep"); oled::line(0,26,"Click to wake"); break;
  }
  oled::show();
}
void setup() {
  Serial.begin(cfg::SERIAL_BAUD); delay(250);
  bool nvs=store::load(settings); if(!nvs) Serial.println("NVS unavailable; settings cannot be saved");
  stick.begin(); oled::begin(); oled::contrast(settings.contrastPct);
  radio::begin(); Serial.printf("Controller: %s\n",radio::error);
  do { session=esp_random(); } while(!session);
  uint32_t now=millis(); lastActivity=now; lastHeartbeat=now-settings.heartbeatMs;
  safeTransition();
}
void loop() {
  uint32_t now=millis(); stick.update(now); updateNeutral(now); updateMode(now);
  receivePackets(now); serviceRadio(now); serviceSleep(now); drawScreen(now);
  if(rc::elapsed(now,lastSerial)>=1000) {
    lastSerial=now; LinkStats::Result ls=stats.result(now,cfg::ACK_GRACE_MS,cfg::LOSS_WINDOW_MS);
    Serial.printf("MAC=%s radio=%s mode=%u calibrated=%u link=%u armed=%u motion=%u x=%u y=%u ACKloss=%u/%u\n",
      WiFi.macAddress().c_str(),radio::error,unsigned(mode),unsigned(calibrationValid(settings.cal)),unsigned(linked(now)),unsigned(armed),unsigned(motion),unsigned(stick.x),unsigned(stick.y),ls.lost,ls.sent);
  }
  delay(1);
}
