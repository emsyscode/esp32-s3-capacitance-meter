#pragma once
#include "Meter.h"
#include <string.h>

namespace screen {
// Same RGB565 frame for the ST7789 and the desktop preview.
constexpr int width = 320, height = 170;
alignas(4) inline uint16_t pixels[height][width];
constexpr uint16_t bg = 0x0863, ink = 0xefbf, dim = 0x9598, mint = 0x4f36,
                   amber = 0xfe48, line = 0x2208, red = 0xfbaa;
inline void rect(int x, int y, int w, int h, uint16_t color) {
  for (int j = y; j < y+h; ++j)
    for (int i = x; i < x+w; ++i)
      if (unsigned(i) < width && unsigned(j) < height) pixels[j][i] = color;
}

// Five columns per glyph, low bit at the top.
constexpr char alphabet[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-/pnu:";
constexpr uint8_t glyphs[][5] = {
  {}, {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
  {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
  {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
  {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
  {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
  {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
  {3,4,120,4,3},{97,81,73,69,67},
  {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
  {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},
  {54,73,73,73,54},{38,73,73,73,62},{0,96,96,0,0},{8,8,8,8,8},
  {96,16,8,4,3},{124,20,20,20,8},{124,4,4,4,120},{60,64,64,32,124},{0,54,54,0,0}
};
static_assert(sizeof(glyphs)/5 == sizeof(alphabet)-1);
inline int span(const char *s, int scale) { return (int(strlen(s))*6-1)*scale; }
inline void text(int x, int y, const char *s, int scale, uint16_t color) {
  for (; *s; ++s, x += 6*scale) {
    const char *found = strchr(alphabet, *s);
    if (!found) continue;
    for (int i = 0; i < 5; ++i)
      for (int j = 0; j < 7; ++j)
        if (glyphs[found-alphabet][i] & (1<<j))
          rect(x+i*scale,y+j*scale,scale,scale,color);
  }
}
inline void center(int y, const char *s, int scale, uint16_t c) {
  text((width-span(s,scale))/2,y,s,scale,c);
}
inline void number(const char *value, const char *unit) {
  constexpr uint8_t segments[] = {63,6,91,79,102,109,125,7,127,111};
  int total = span(unit,4)+10;
  for (const char *p=value; *p; ++p) total += *p=='.' ? 14 : 49;
  int x = (width-total)/2;
  for (; *value; ++value) {
    if (*value == '.') { rect(x-2,114,9,9,ink); x+=14; continue; }
    const int mask = segments[*value-'0'];
    if (mask & 1) rect(x+5,46,31,8,ink);
    if (mask & 2) rect(x+33,51,8,31,ink);
    if (mask & 4) rect(x+33,87,8,31,ink);
    if (mask & 8) rect(x+5,115,31,8,ink);
    if (mask & 16) rect(x,87,8,31,ink);
    if (mask & 32) rect(x,51,8,31,ink);
    if (mask & 64) rect(x+5,81,31,7,ink);
    x+=49;
  }
  text(x+10,95,unit,4,mint);
}
inline void draw(meter::Range range, bool calibrated, const meter::Reading &v,
                 const char *footer, uint16_t accent = mint) {
  rect(0,0,width,height,bg);
  rect(13,17,26,2,accent);
  rect(22,9,3,18,accent); rect(28,9,3,18,accent); rect(25,16,3,5,bg);
  text(49,11,meter::name(range),2,accent);
  if (meter::measuring(range)) {
    const char *status = calibrated ? "CAL" : "ESTIMATE";
    text(307-span(status,2),11,status,2,calibrated ? mint : amber);
  }
  rect(12,34,296,1,line);
  rect(12,134,296,1,line);
  if (*v.digits) number(v.digits,v.unit);
  else {
    int scale = span(v.hint,4) <= 300 ? 4 : 3;
    center(85-7*scale/2,v.hint,scale,accent);
  }
  center(145,footer,span(footer,2) <= 302 ? 2 : 1,dim);
}
} // namespace screen
