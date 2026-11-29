#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_idf_version.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "protocol.h"
#include "config.h"

namespace radio {
struct Received { rc::Packet p; int8_t rssi; bool rssiValid; uint32_t receivedAt; };
static QueueHandle_t inbox=nullptr;
static portMUX_TYPE txMux=portMUX_INITIALIZER_UNLOCKED;
static bool busy=false;
inline void clearBusy() { portENTER_CRITICAL(&txMux); busy=false; portEXIT_CRITICAL(&txMux); }
static bool ready=false;
static const char *error="not started";
static void onReceive(const esp_now_recv_info_t *info,const uint8_t *data,int len) {
  if (!info || !info->src_addr || !inbox || memcmp(info->src_addr,cfg::PEER_MAC,6)) return;
  Received r{}; r.receivedAt=millis();
  if (len<0 || !rc::decode(data,static_cast<size_t>(len),r.p)) return;
  if (info->rx_ctrl) { r.rssi=info->rx_ctrl->rssi; r.rssiValid=true; }
  // Wi-Fi task, not an ISR. Never block or touch OLED/NVS here.
  xQueueSend(inbox,&r,0);
}
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5,5,0)
static void onSend(const esp_now_send_info_t *,esp_now_send_status_t) {
#else
static void onSend(const uint8_t *,esp_now_send_status_t) {
#endif
  clearBusy();
}
inline bool nonzero(const uint8_t *p,size_t n) { for(size_t i=0;i<n;++i) if(p[i]) return true; return false; }
inline bool begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false,false); // no infrastructure Wi-Fi association
  WiFi.setSleep(false);
  Serial.print("STA MAC: "); Serial.println(WiFi.macAddress());
  if (!nonzero(cfg::PEER_MAC,6) || (cfg::PEER_MAC[0]&1)) { error="set peer MAC"; return false; }
  if (!nonzero(cfg::PMK,16) || !nonzero(cfg::LMK,16) || !memcmp(cfg::PMK,cfg::LMK,16)) { error="set unique keys"; return false; }
  if (esp_wifi_set_channel(cfg::CHANNEL,WIFI_SECOND_CHAN_NONE)!=ESP_OK) { error="WiFi channel"; return false; }
  inbox=xQueueCreate(32,sizeof(Received));
  if (!inbox) { error="RX queue"; return false; }
  if (esp_now_init()!=ESP_OK) { error="ESP-NOW init"; return false; }
  if (esp_now_set_pmk(cfg::PMK)!=ESP_OK) { error="PMK"; return false; }
  esp_now_peer_info_t peer{};
  memcpy(peer.peer_addr,cfg::PEER_MAC,6); memcpy(peer.lmk,cfg::LMK,16);
  peer.channel=cfg::CHANNEL; peer.ifidx=WIFI_IF_STA; peer.encrypt=true;
  if (esp_now_add_peer(&peer)!=ESP_OK) { error="add peer"; return false; }
  if (esp_now_register_recv_cb(onReceive)!=ESP_OK || esp_now_register_send_cb(onSend)!=ESP_OK) { error="callbacks"; return false; }
  ready=true; error="OK"; return true;
}
inline bool available() {
  portENTER_CRITICAL(&txMux); bool free=!busy; portEXIT_CRITICAL(&txMux); return ready && free;
}
inline bool send(const rc::Packet &p) {
  if (!ready) return false;
  portENTER_CRITICAL(&txMux); bool free=!busy; if(free) busy=true; portEXIT_CRITICAL(&txMux);
  if(!free) return false;
  if (esp_now_send(cfg::PEER_MAC,reinterpret_cast<const uint8_t*>(&p),sizeof(p))!=ESP_OK) {
    clearBusy(); return false;
  }
  return true;
}
inline bool receive(Received &r) { return inbox && xQueueReceive(inbox,&r,0)==pdTRUE; }
inline void shutdown() {
  if (ready) esp_now_deinit();
  ready=false; WiFi.mode(WIFI_OFF);
  // Queue remains allocated until reset; avoids racing an in-flight callback.
}
}
