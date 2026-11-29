#pragma once
#include "protocol.h"
#include <stdint.h>

// Hardware-independent rolling application ACK statistic. Only accepted TX
// submissions count; ACKs must match session/seq and arrive in the grace period.
class LinkStats {
public:
  struct Entry { uint32_t seq=0, time=0; uint16_t flags=0; uint8_t type=0; bool used=false, ack=false; };
  struct Result { unsigned sent=0, lost=0; };
  static constexpr unsigned CAPACITY=256;
private:
  Entry entries[CAPACITY]{};
public:
  void sent(const rc::Packet &p,uint32_t now) {
    Entry &e=entries[p.seq%CAPACITY]; e.seq=p.seq; e.time=now; e.flags=p.flags; e.type=p.type; e.used=true; e.ack=false;
  }
  bool acknowledge(uint32_t seq,uint32_t now,uint32_t grace,Entry &copy) {
    Entry &e=entries[seq%CAPACITY];
    if(!e.used || e.seq!=seq || e.ack || rc::elapsed(now,e.time)>grace) return false;
    e.ack=true; copy=e; return true;
  }
  Result result(uint32_t now,uint32_t grace,uint32_t window) const {
    Result r;
    for(const Entry &e:entries) if(e.used) {
      uint32_t age=rc::elapsed(now,e.time);
      if(age>=grace && age<window+grace) { ++r.sent; if(!e.ack) ++r.lost; }
    }
    return r;
  }
};
