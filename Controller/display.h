#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

namespace oled {
static Adafruit_SSD1306 d(cfg::OLED_WIDTH,cfg::OLED_HEIGHT,&Wire,-1,cfg::I2C_HZ,cfg::I2C_HZ);
static bool ok=false;
inline bool begin() {
  Wire.begin(cfg::PIN_SDA,cfg::PIN_SCL,cfg::I2C_HZ);
  Wire.setTimeOut(20);
  for(uint8_t addr=0x3C;addr<=0x3D;++addr) {
    Wire.beginTransmission(addr);
    if(Wire.endTransmission()==0 && d.begin(SSD1306_SWITCHCAPVCC,addr,false,false)) {
      ok=true; Serial.printf("OLED: 0x%02X\n",addr); break;
    }
  }
  if(!ok) Serial.println("OLED not found at 0x3C/0x3D; driving disabled");
  return ok;
}
inline void contrast(uint16_t pct) {
  if(ok) { d.ssd1306_command(SSD1306_SETCONTRAST); d.ssd1306_command(uint8_t(pct*255/100)); }
}
inline void clear() { if(ok) { d.clearDisplay(); d.setTextSize(1); d.setTextColor(SSD1306_WHITE); d.setTextWrap(false); } }
inline void line(int x,int y,const char *s) { d.setCursor(x,y); d.print(s); }
inline void title(const char *s) { line(0,0,s); d.drawFastHLine(0,10,128,SSD1306_WHITE); }
inline void show() { if(ok) d.display(); }
inline void off() {
  if(ok) {
    d.ssd1306_command(SSD1306_DISPLAYOFF);
    d.ssd1306_command(SSD1306_CHARGEPUMP);
    d.ssd1306_command(0x10); // Disable internal charge pump during deep sleep.
  }
}
}
