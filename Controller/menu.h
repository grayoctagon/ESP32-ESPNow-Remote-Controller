#pragma once
#include "settings.h"
#include "joystick.h"
#include "display.h"

namespace menu {
enum Item : uint8_t { BACK,CAL,TX,HEARTBEAT,IDLE,COUNTDOWN,AUTO_SLEEP,DEADZONE,DISPLAY,CONTRAST,ITEM_COUNT };
static const char *labels[]={"<- Back","Calibrate","TX rate","Heartbeat","Idle time","Countdown","Auto sleep","Deadzone","Display Hz","Contrast"};
struct Range { uint16_t lo,hi,step; const char *key,*unit; };
inline Range range(Item i) {
  switch(i) {
    case TX:return {5,30,1,"tx","Hz"}; case HEARTBEAT:return {250,2000,250,"hb","ms"};
    case IDLE:return {5,600,5,"idle","s"}; case COUNTDOWN:return {1,60,1,"countdown","s"};
    case AUTO_SLEEP:return {0,1,1,"autosleep",""}; case DEADZONE:return {1,15,1,"deadzone","%"};
    case DISPLAY:return {2,15,1,"display","Hz"}; case CONTRAST:return {5,100,5,"contrast","%"};
    default:return {0,0,1,"",""};
  }
}
inline uint16_t value(Item i,const Settings &s) {
  switch(i) {
    case TX:return s.txHz; case HEARTBEAT:return s.heartbeatMs; case IDLE:return s.idleSec;
    case COUNTDOWN:return s.countdownSec; case AUTO_SLEEP:return s.autoSleep; case DEADZONE:return s.deadzonePct;
    case DISPLAY:return s.displayHz; case CONTRAST:return s.contrastPct; default:return 0;
  }
}
inline bool commit(Item i,uint16_t v,Settings &s) {
  // Preserve the old runtime setting if saving failed.
  if(i==AUTO_SLEEP) { if(!store::saveAuto(v!=0)) return false; s.autoSleep=v!=0; return true; }
  if(!store::saveValue(range(i).key,v)) return false;
  switch(i) {
    case TX:s.txHz=v;break; case HEARTBEAT:s.heartbeatMs=v;break; case IDLE:s.idleSec=v;break;
    case COUNTDOWN:s.countdownSec=v;break; case DEADZONE:s.deadzonePct=v;break;
    case DISPLAY:s.displayHz=v;break; case CONTRAST:s.contrastPct=v;oled::contrast(v);break; default:break;
  }
  return true;
}
inline void format(Item i,uint16_t v,char *buf,size_t n) {
  if(i==AUTO_SLEEP) snprintf(buf,n,"%s",v?"ON":"OFF");
  else snprintf(buf,n,"%u%s",unsigned(v),range(i).unit);
}
struct Repeat {
  int dir=0; uint32_t since=0,last=0; bool first=true,blocked=true;
  void reset() { dir=0; blocked=true; first=true; }
  int step(int v,uint32_t now) {
    if(abs(v)<350) { dir=0; blocked=false; first=true; return 0; }
    if(blocked || abs(v)<550) return 0;
    int d=v>0?1:-1;
    if(d!=dir) { dir=d; since=last=now; first=true; return d; }
    if(rc::elapsed(now,since)>=cfg::MENU_REPEAT_START_MS && rc::elapsed(now,last)>=cfg::MENU_REPEAT_MS) {
      last=now; first=false; return d;
    }
    return 0;
  }
};
struct State {
  Item selected=BACK; bool editing=false; uint16_t draft=0; Repeat x,y;
  void enter() { selected=BACK; editing=false; x.reset(); y.reset(); }
  void resetAxes() { x.reset(); y.reset(); }
  // Returns selected action on a non-editing click, or -1 otherwise.
  int update(const Joystick &j,Settings &s,uint32_t now,bool &saveError) {
    if(j.click) {
      if(editing) { saveError=!commit(selected,draft,s); editing=false; resetAxes(); return -1; }
      if(selected==BACK || selected==CAL) return selected;
      draft=value(selected,s); editing=true; resetAxes(); return -1;
    }
    if(editing) {
      int dir=x.step(j.menuX(s.cal),now);
      if(dir) { Range r=range(selected); draft=constrain(int(draft)+dir*int(r.step),int(r.lo),int(r.hi)); }
    } else {
      int dir=y.step(j.menuY(s.cal),now);
      if(dir) selected=static_cast<Item>(constrain(int(selected)+dir,0,int(ITEM_COUNT)-1));
    }
    return -1;
  }
  void draw(const Settings &s,bool saveError) {
    if(editing) {
      oled::title("EDIT SETTING"); oled::line(0,15,labels[selected]);
      char b[20]; format(selected,draft,b,sizeof(b)); oled::d.setTextSize(2); oled::line(0,29,b); oled::d.setTextSize(1);
      oled::line(0,54,"X: change / click OK"); return;
    }
    oled::title(saveError?"SAVE FAILED":"SETTINGS");
    int start=constrain(int(selected)-2,0,int(ITEM_COUNT)-5);
    for(int row=0;row<5;++row) {
      Item item=static_cast<Item>(start+row); int y0=13+row*10;
      if(item==selected) { oled::d.fillRect(0,y0-1,128,10,SSD1306_WHITE); oled::d.setTextColor(SSD1306_BLACK); }
      oled::line(1,y0,labels[item]);
      if(item>=TX) { char b[16]; format(item,value(item,s),b,sizeof(b)); oled::line(127-int(strlen(b))*6,y0,b); }
      if(item==CAL) oled::line(103,y0,calibrationValid(s.cal)?"OK":"NEW");
      oled::d.setTextColor(SSD1306_WHITE);
    }
  }
};
}
