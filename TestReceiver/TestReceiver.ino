#include "config.h"
#include "radio.h"
#include "receiver_state.h"

ReceiverState receiver;
uint32_t replySeq=1,lastPrint=0,lastTelemetry=0,lastRx=0;
int8_t lastRssi=0; bool rssiValid=false,receivedAny=false;
// ACK FIFO. When full, drop oldest ACK; never delay a safety decision.
constexpr unsigned ACK_CAP=32;
rc::Packet acks[ACK_CAP]; unsigned head=0,count=0;
void queueAck(rc::Packet p) {
  if(count==ACK_CAP) { head=(head+1)%ACK_CAP; --count; }
  acks[(head+count)%ACK_CAP]=p; ++count;
}
void setup() {
  Serial.begin(cfg::SERIAL_BAUD); delay(300);
  radio::begin(); Serial.printf("Receiver: %s\n",radio::error);
  Serial.println("TEST ONLY - no motor output configured");
}
void loop() {
  uint32_t now=millis(); receiver.tick(now);
  radio::Received r;
  while(radio::receive(r)) {
    if(r.p.type!=rc::CONTROL && r.p.type!=rc::STOP && r.p.type!=rc::HEARTBEAT) continue;
    now=millis(); receivedAny=true; lastRx=now; lastRssi=r.rssi; rssiValid=r.rssiValid;
    bool accepted=receiver.accept(r.p,now,r.receivedAt);
    rc::Packet ack=rc::make(rc::ACK,r.p.session,replySeq++,now);
    ack.ackSeq=r.p.seq; ack.flags=receiver.flags(accepted);
    if(rssiValid) { ack.flags|=rc::RSSI_VALID; ack.rssi=lastRssi; }
    queueAck(ack);
  }
  now=millis(); receiver.tick(now);
  if(count && radio::available()) {
    if(radio::send(acks[head])) { head=(head+1)%ACK_CAP; --count; }
  } else if(!count && radio::available() && receivedAny && receiver.currentSession() && rc::elapsed(now,lastRx)<3000 && rc::elapsed(now,lastTelemetry)>=1000) {
    rc::Packet t=rc::make(rc::TELEMETRY,receiver.currentSession(),replySeq++,now);
    t.flags=receiver.flags(false); if(rssiValid) { t.flags|=rc::RSSI_VALID; t.rssi=lastRssi; }
    // batteryMv remains 0 and BATTERY_VALID unset: no battery sensor in V1.
    if(radio::send(t)) lastTelemetry=now;
  }
  if(rc::elapsed(now,lastPrint)>=500) {
    lastPrint=now;
    Serial.printf("MAC=%s radio=%s state=%s ready=%u rawX=%u rawY=%u RSSI=%d ackQueue=%u\n",
      WiFi.macAddress().c_str(),radio::error,receiver.active?"CONTROL":"STOP",
      unsigned(receiver.ready),unsigned(receiver.x),unsigned(receiver.y),int(lastRssi),count);
  }
  delay(1);
}
