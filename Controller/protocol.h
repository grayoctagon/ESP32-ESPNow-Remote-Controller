#ifndef RC_V1_PROTOCOL_H
#define RC_V1_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Wire protocol V1: fixed 32 bytes, little endian (ESP32). No implicit padding.
namespace rc {
constexpr uint16_t MAGIC = 0x4352; // ASCII RC on the wire
constexpr uint8_t VERSION = 1;
enum Type : uint8_t { CONTROL=1, STOP=2, HEARTBEAT=3, ACK=4, TELEMETRY=5 };
enum Flags : uint16_t {
  NEUTRAL_READY=1u<<0, // controller: safe neutral, may arm receiver
  RX_READY=1u<<1, RX_ACTIVE=1u<<2, RX_ACCEPTED=1u<<3,
  RSSI_VALID=1u<<4, BATTERY_VALID=1u<<5
};
struct __attribute__((packed)) Packet {
  uint16_t magic;
  uint8_t version, type;
  uint32_t session, seq, ackSeq;
  uint16_t x, y, flags;
  int8_t rssi;
  uint8_t reserved;
  uint16_t batteryMv, reserved2;
  uint32_t uptimeMs;
};
static_assert(sizeof(Packet)==32, "Protocol layout changed");
static_assert(offsetof(Packet, uptimeMs)==28, "Protocol layout changed");
inline Packet make(Type type, uint32_t session, uint32_t seq, uint32_t now) {
  Packet p{}; p.magic=MAGIC; p.version=VERSION; p.type=type;
  p.session=session; p.seq=seq; p.uptimeMs=now; return p;
}
inline bool decode(const uint8_t *data, size_t len, Packet &p) {
  if (!data || len!=sizeof(p)) return false;
  memcpy(&p,data,sizeof(p));
  if (p.magic!=MAGIC || p.version!=VERSION || !p.session || p.reserved || p.reserved2) return false;
  switch(p.type) {
    case CONTROL:
      return p.ackSeq==0 && p.flags==0 && p.x<=4095 && p.y<=4095
        && p.rssi==0 && p.batteryMv==0;
    case STOP: case HEARTBEAT:
      return p.ackSeq==0 && (p.flags & ~NEUTRAL_READY)==0 && p.x<=4095 && p.y<=4095
        && p.rssi==0 && p.batteryMv==0;
    case ACK:
      return p.ackSeq!=0 && p.x==0 && p.y==0 && p.batteryMv==0
        && (p.flags & ~(RX_READY|RX_ACTIVE|RX_ACCEPTED|RSSI_VALID))==0
        && (!(p.flags&RX_ACTIVE) || (p.flags&RX_READY))
        && ((p.flags&RSSI_VALID) || p.rssi==0);
    case TELEMETRY:
      return p.ackSeq==0 && p.x==0 && p.y==0
        && (p.flags & ~(RX_READY|RX_ACTIVE|RX_ACCEPTED|RSSI_VALID|BATTERY_VALID))==0
        && (!(p.flags&RX_ACTIVE) || (p.flags&RX_READY))
        && ((p.flags&RSSI_VALID) || p.rssi==0)
        && ((p.flags&BATTERY_VALID) || p.batteryMv==0);
    default: return false;
  }
}
inline bool newer(uint32_t a, uint32_t b) { return a!=b && uint32_t(a-b)<0x80000000u; }
inline uint32_t elapsed(uint32_t now, uint32_t then) { return now-then; }
constexpr uint32_t FAILSAFE_MS=300;
}

#endif // RC_V1_PROTOCOL_H
