#include <cassert>
#include <cstdio>
#include "../Controller/link_stats.h"
#include "../TestReceiver/receiver_state.h"

using namespace rc;
Packet command(Type t,uint32_t seq,uint16_t flags=0,uint32_t session=17) {
  Packet p=make(t,session,seq,0); p.x=1234;p.y=3456;p.flags=flags;return p;
}
void protocol() {
  Packet p=command(CONTROL,1),out{};
  assert(decode(reinterpret_cast<const uint8_t*>(&p),32,out)); assert(out.x==1234 && out.y==3456);
  assert(!decode(reinterpret_cast<const uint8_t*>(&p),31,out));
  p.version=2; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.version=1;
  p.x=4096; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.x=0;
  p.flags=NEUTRAL_READY; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.flags=0;
  p.ackSeq=99; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.ackSeq=0;
  p.rssi=-42; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.rssi=0;

  p=command(STOP,2,NEUTRAL_READY); assert(decode(reinterpret_cast<const uint8_t*>(&p),32,out));
  p.batteryMv=3300; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.batteryMv=0;

  p=command(ACK,1,RX_ACTIVE); assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out));
  p.flags=RX_ACTIVE|RX_READY; p.ackSeq=1; p.x=0; p.y=0; assert(decode(reinterpret_cast<const uint8_t*>(&p),32,out));
  p.ackSeq=0; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.ackSeq=1;
  p.x=7; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.x=0;
  p.rssi=-55; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.flags|=RSSI_VALID; assert(decode(reinterpret_cast<const uint8_t*>(&p),32,out));

  p=make(TELEMETRY,17,5,0); p.flags=RX_READY; assert(decode(reinterpret_cast<const uint8_t*>(&p),32,out));
  p.ackSeq=2; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.ackSeq=0;
  p.batteryMv=3700; assert(!decode(reinterpret_cast<const uint8_t*>(&p),32,out)); p.flags|=BATTERY_VALID; assert(decode(reinterpret_cast<const uint8_t*>(&p),32,out));

  assert(newer(0,UINT32_MAX));assert(!newer(UINT32_MAX,0));assert(!newer(1,1));
}

void failsafe() {
  ReceiverState rx;
  assert(!rx.accept(command(CONTROL,1),0,0));assert(!rx.active);
  assert(rx.accept(command(STOP,2,NEUTRAL_READY),10,10));assert(rx.ready && !rx.active);
  assert(rx.accept(command(CONTROL,3),20,20));assert(rx.active && rx.x==1234);
  assert(!rx.accept(command(CONTROL,3),200,200)); // duplicate cannot refresh watchdog
  rx.tick(319);assert(rx.active);rx.tick(320);assert(!rx.active && !rx.ready);
  assert(!rx.accept(command(CONTROL,4),321,321));
  assert(rx.accept(command(HEARTBEAT,5,NEUTRAL_READY),330,330));assert(rx.ready && !rx.active);
  assert(rx.accept(command(CONTROL,6),340,340));assert(rx.active);
  assert(rx.accept(command(HEARTBEAT,7),350,350));assert(!rx.ready && !rx.active);
  assert(!rx.accept(command(CONTROL,6),360,360)); // out of order
  assert(rx.accept(command(STOP,8,NEUTRAL_READY),370,370));
  assert(!rx.accept(command(CONTROL,9),700,400)); // stale queued control
  assert(rx.accept(command(CONTROL,10),710,705));rx.tick(1004);assert(rx.active);
  rx.tick(1005);assert(!rx.active);
  assert(rx.accept(command(STOP,11,NEUTRAL_READY),1010,1010));
  assert(!rx.accept(command(CONTROL,1,0,18),1020,1020));assert(!rx.active && !rx.ready);
  assert(rx.accept(command(HEARTBEAT,2,NEUTRAL_READY,18),1030,1030));
  assert(!rx.accept(command(HEARTBEAT,12,NEUTRAL_READY,17),1040,1040)); // stale prior session cannot reclaim receiver
  rx.tick(7530);assert(!rx.ready); // expired idle arming lease
  assert(!rx.accept(command(CONTROL,3,0,18),7531,7531));
  ReceiverState wrap; assert(wrap.accept(command(STOP,UINT32_MAX,NEUTRAL_READY),UINT32_MAX-10,UINT32_MAX-10));
  assert(wrap.accept(command(CONTROL,0),UINT32_MAX-5,UINT32_MAX-5));wrap.tick(294);assert(!wrap.active);
}
void ackStats() {
  LinkStats s; LinkStats::Entry e;
  s.sent(command(CONTROL,1),0);s.sent(command(CONTROL,2),50);s.sent(command(CONTROL,3),100);
  assert(s.acknowledge(1,200,500,e));assert(e.type==CONTROL);
  assert(!s.acknowledge(1,201,500,e));assert(!s.acknowledge(4,201,500,e));
  assert(!s.acknowledge(2,551,500,e));
  auto r=s.result(499,500,5000); assert(r.sent==0);
  r=s.result(550,500,5000);assert(r.sent==2 && r.lost==1);
  r=s.result(600,500,5000);assert(r.sent==3 && r.lost==2);
  r=s.result(5600,500,5000);assert(r.sent==0);
  LinkStats wrap; wrap.sent(command(HEARTBEAT,UINT32_MAX,NEUTRAL_READY),UINT32_MAX-100);
  assert(wrap.acknowledge(UINT32_MAX,50,500,e));assert(e.flags==NEUTRAL_READY);
  r=wrap.result(500,500,5000);assert(r.sent==1 && r.lost==0);
}
int main() { protocol(); failsafe(); ackStats(); std::puts("PASS: protocol validation, duplicate/out-of-order, session rollover protection, stale RX, failsafe, idle lease, wraparound, ACK loss"); }
