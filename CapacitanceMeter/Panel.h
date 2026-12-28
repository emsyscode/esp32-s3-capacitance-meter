#pragma once
#include <Arduino.h>
#include <SPI.h>

// ST7789 SPI breakout, 320 x 170 in landscape.
namespace panel {
constexpr int cs = 10, mosi = 11, sck = 12, dc = 9, rst = 8;
constexpr int width = 320, height = 170, xOffset = 0, yOffset = 35;
constexpr uint32_t clockHz = 20000000;
constexpr bool invert = true, bgr = false, flip = false;

inline void command(uint8_t code) {
  digitalWrite(dc, LOW);
  SPI.write(code);
  digitalWrite(dc, HIGH);
}

inline void select() {
  SPI.beginTransaction(SPISettings(clockHz, MSBFIRST, SPI_MODE0));
  digitalWrite(cs, LOW);
}
inline void release() {
  digitalWrite(cs, HIGH);
  SPI.endTransaction();
}

inline void begin() {
  pinMode(cs, OUTPUT);
  digitalWrite(cs, HIGH);
  pinMode(dc, OUTPUT);
  pinMode(rst, OUTPUT);
  SPI.begin(sck, -1, mosi, -1);
  digitalWrite(rst, LOW);
  delay(20);
  digitalWrite(rst, HIGH);
  delay(150);
  select();
  command(0x11); // Sleep out
  delay(120);
  command(0x3A); SPI.write(0x55); // RGB565
  command(0x36); SPI.write((flip ? 0x60 : 0xA0) | (bgr ? 0x08 : 0));
  command(invert ? 0x21 : 0x20);
  command(0x13); // Normal mode
  release();
}

inline void startFrame() {
  select();
  command(0x2A); SPI.write16(xOffset); SPI.write16(xOffset + width - 1);
  command(0x2B); SPI.write16(yOffset); SPI.write16(yOffset + height - 1);
  command(0x2C);
}

inline void display(bool on) {
  select();
  command(on ? 0x29 : 0x28);
  release();
}
}  // namespace panel
