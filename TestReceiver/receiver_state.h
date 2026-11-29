#pragma once
#include "protocol.h"

// Pure receiver-side safety state. No motor output in this test project.
class ReceiverState {
  bool haveSession=false,havePreviousSession=false;
  uint32_t session=0,previousSession=0,lastSeq=0,lastControl=0,lastReady=0;
public:
  bool ready=false,active=false;
  uint16_t x=0,y=0;
  void stop() { active=false; x=y=0; }
  void disarm() { stop(); ready=false; }
  void tick(uint32_t now) { if(active && rc::elapsed(now,lastControl)>=rc::FAILSAFE_MS) disarm(); else if(ready && !active && rc::elapsed(now,lastReady)>=6500) disarm(); }
  bool accept(const rc::Packet &p,uint32_t now,uint32_t arrived) {
    tick(now);
    if(rc::elapsed(now,arrived)>=rc::FAILSAFE_MS) return false;
    if(p.type!=rc::CONTROL && p.type!=rc::STOP && p.type!=rc::HEARTBEAT) return false;
    if(!haveSession || session!=p.session) {
      disarm();
      if(p.type==rc::CONTROL) return false;
      if(havePreviousSession && p.session==previousSession) return false;
      if(haveSession) { previousSession=session; havePreviousSession=true; }
      haveSession=true; session=p.session; lastSeq=p.seq;
    } else {
      if(!rc::newer(p.seq,lastSeq)) return false;
      lastSeq=p.seq;
    }
    if(p.type==rc::CONTROL) {
      if(!ready) return false;
      active=true; x=p.x; y=p.y; lastControl=arrived; return true;
    }
    // Every STOP or HEARTBEAT is a safe-state command, never extends motion.
    stop(); ready=(p.flags&rc::NEUTRAL_READY)!=0; lastReady=arrived; return true;
  }
  uint16_t flags(bool accepted) const {
    return (ready?rc::RX_READY:0)|(active?rc::RX_ACTIVE:0)|(accepted?rc::RX_ACCEPTED:0);
  }
  uint32_t currentSession() const { return session; }
};
