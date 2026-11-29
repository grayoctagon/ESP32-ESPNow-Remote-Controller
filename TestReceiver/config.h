#pragma once
#include <stdint.h>
namespace cfg {
constexpr uint8_t CHANNEL=6;
constexpr uint8_t PEER_MAC[6]={0,0,0,0,0,0}; // controller STA MAC
constexpr uint8_t PMK[16]={0}; // same as controller
constexpr uint8_t LMK[16]={0}; // same as controller
constexpr uint32_t SERIAL_BAUD=115200;
}
