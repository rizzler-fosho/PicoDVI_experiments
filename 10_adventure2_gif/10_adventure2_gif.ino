// 10_adventure2_gif
// Plays adventure2.gif on Adafruit Feather RP2040 DVI
// with C64-style gradient scrolling text ticker at the bottom

#include <PicoDVI.h>
#include <AnimatedGIF.h>
#include "adventure2_gif.h"

DVIGFX16 display(DVI_RES_320x240p60, adafruit_feather_dvi_cfg);
AnimatedGIF gif;

#define DISP_W    320
#define DISP_H    240
#define TEXT_H     18   // bottom strip height in pixels
#define TEXT_Y    (DISP_H - TEXT_H)
#define TEXT_SIZE   2
#define CHAR_W     12   // 6 * TEXT_SIZE

// Center the 500x290 GIF on the 320x240 display (crops edges)
#define GIF_OX  ((DISP_W - 500) / 2)   // -90
#define GIF_OY  ((DISP_H - 290) / 2)   // -25

// C64 VICE palette in RGB565
static const uint16_t c64[] = {
  0x0000, // black
  0xFFFF, // white
  0x69A5, // red
  0x7536, // cyan
  0x69F0, // purple
  0x5C68, // green
  0x314F, // blue
  0xBE2D, // yellow
  0x6A64, // orange
  0x41C0, // brown
  0x9B2B, // light red
  0x4228, // dark grey
  0x6B6D, // medium grey
  0x9E90, // light green
  0x6AF6, // light blue
  0x94B2, // light grey
};

const char* msg =
  "Eat more trees. Momma said it was for meeee. "
  "It's a beautiful day, unless you are a bird building a nest... Sorry.   ";

int      scroll_x       = DISP_W;
uint8_t  hue_phase      = 0;
uint32_t last_scroll_ms = 0;

// Callback: write one decoded GIF row directly into the framebuffer.
// The 500x290 GIF is offset so its center lands on the 320x240 display.
// v2.x API: pPixels are palette indices; pPalette is RGB565.
void GIFDraw(GIFDRAW *pDraw) {
  int sy = pDraw->iY + pDraw->y + GIF_OY;
  if (sy < 0 || sy >= TEXT_Y) return;

  uint16_t *fb  = display.getBuffer();
  uint8_t  *src = pDraw->pPixels;
  uint16_t *pal = pDraw->pPalette;

  int sx0    = pDraw->iX + GIF_OX;
  int clip_l = max(0, -sx0);
  int clip_r = min((int)pDraw->iWidth, DISP_W - sx0);
  if (clip_l >= clip_r) return;

  uint16_t *dst = fb + sy * DISP_W + sx0 + clip_l;
  src += clip_l;
  int len = clip_r - clip_l;

  if (pDraw->ucHasTransparency) {
    uint8_t t = pDraw->ucTransparent;
    for (int x = 0; x < len; x++)
      if (src[x] != t) dst[x] = pal[src[x]];
  } else {
    for (int x = 0; x < len; x++)
      dst[x] = pal[src[x]];
  }
}

void draw_scroll() {
  display.fillRect(0, TEXT_Y, DISP_W, TEXT_H, 0x0000);
  int len = strlen(msg);
  for (int i = 0; i < len; i++) {
    int cx = scroll_x + i * CHAR_W;
    if (cx + CHAR_W <= 0 || cx >= DISP_W) continue;
    uint16_t col = c64[(i + hue_phase) & 0xF];
    display.drawChar(cx, TEXT_Y + 1, msg[i], col, 0x0000, TEXT_SIZE);
  }
}

void setup() {
  if (!display.begin()) {
    pinMode(LED_BUILTIN, OUTPUT);
    for (;;) digitalWrite(LED_BUILTIN, (millis() / 500) & 1);
  }
  gif.begin(GIF_PALETTE_RGB565_LE);
  gif.open((uint8_t*)adventure2_gif, adventure2_gif_len, GIFDraw);
}

void loop() {
  if (!gif.playFrame(false, NULL)) {
    gif.reset();
  }

  uint32_t now = millis();
  if (now - last_scroll_ms >= 20) {
    last_scroll_ms = now;
    scroll_x--;
    if (scroll_x < -(int)(strlen(msg) * CHAR_W))
      scroll_x = DISP_W;
    // shift gradient every 4 pixels scrolled
    if (((-scroll_x) & 3) == 0)
      hue_phase = (hue_phase + 1) & 0xF;
  }

  draw_scroll();
}
