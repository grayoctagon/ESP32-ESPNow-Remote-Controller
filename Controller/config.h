#pragma once
#include <stdint.h>
namespace cfg {
constexpr uint8_t PIN_X=0, PIN_Y=1, PIN_BUTTON=3, PIN_SDA=6, PIN_SCL=7;
constexpr uint8_t CHANNEL=6; // same on both devices, 1..13 where legal
// Replace with the OTHER device's Wi-Fi STA MAC (printed on USB serial).
constexpr uint8_t PEER_MAC[6]={0,0,0,0,0,0};
// Replace BOTH arrays with independent random 16-byte keys; copy the SAME
// two keys to both devices. All-zero and identical keys are refused.
constexpr uint8_t PMK[16]={0};
constexpr uint8_t LMK[16]={0};
constexpr uint32_t SERIAL_BAUD=115200;
constexpr uint32_t I2C_HZ=400000;
constexpr uint8_t OLED_WIDTH=128, OLED_HEIGHT=64;
constexpr uint32_t JOYSTICK_SAMPLE_MS=10, BUTTON_DEBOUNCE_MS=30;
constexpr uint32_t DRIVE_ACK_TIMEOUT_MS=500;
constexpr uint32_t ACK_GRACE_MS=500, LOSS_WINDOW_MS=5000;
constexpr uint32_t MENU_REPEAT_START_MS=400, MENU_REPEAT_MS=140;
constexpr uint32_t NEUTRAL_DWELL_MS=150;
constexpr uint8_t STOP_REPEATS=3;
constexpr uint32_t STOP_REPEAT_MS=35;
}
