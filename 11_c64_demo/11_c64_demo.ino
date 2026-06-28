// 11_c64_demo
// C64-style DVI demo for Adafruit Feather RP2040 DVI
// Starfield + copper sine bars + bouncing sine text scroller
// Pure PicoDVI framebuffer ops — no external assets or libs

#include <PicoDVI.h>

DVIGFX16 display(DVI_RES_320x240p60, adafruit_feather_dvi_cfg);

// C64 VICE palette in RGB565
static const uint16_t c64[] = {
  0x0000, // 0  black
  0xFFFF, // 1  white
  0x69A5, // 2  red
  0x7536, // 3  cyan
  0x69F0, // 4  purple
  0x5C68, // 5  green
  0x314F, // 6  blue
  0xBE2D, // 7  yellow
  0x6A64, // 8  orange
  0x41C0, // 9  brown
  0x9B2B, // 10 light red
  0x4228, // 11 dark grey
  0x6B6D, // 12 medium grey
  0x9E90, // 13 light green
  0x6AF6, // 14 light blue
  0x94B2, // 15 light grey
};

// Bright subset used for text (avoids dark palette entries)
static const uint8_t bright[] = { 1, 7, 3, 13, 14, 15, 10, 8 };

// Rainbow wave for title: blue→ltblue→cyan→white→yellow→orange→…→blue
static const uint8_t title_wave[] = { 6, 14, 3, 1, 7, 8, 1, 3, 14, 6 };

// Bar colors: one per copper bar
static const uint8_t bar_pal[] = { 7, 3, 5, 14, 13, 8, 4 };

// Halve each RGB565 channel by right-shifting sh bits
inline uint16_t dim565(uint16_t c, uint8_t sh) {
  return (((c >> 11) & 0x1F) >> sh) << 11 |
         (((c >>  5) & 0x3F) >> sh) <<  5 |
         ((c & 0x1F) >> sh);
}

// ── STARFIELD ──────────────────────────────────────────────────────────────
#define N_STARS 80
struct Star { int16_t x, y; uint8_t spd; } stars[N_STARS];

void stars_init() {
  for (int i = 0; i < N_STARS; i++) {
    stars[i].x = random(320);
    stars[i].y = random(240);
    stars[i].spd = 1 + random(3);
  }
}

void stars_draw() {
  for (int i = 0; i < N_STARS; i++) {
    if (--stars[i].x < 0) { stars[i].x = 319; stars[i].y = random(240); }
    uint16_t col = stars[i].spd == 1 ? c64[11] :
                   stars[i].spd == 2 ? c64[15] : c64[1];
    display.drawPixel(stars[i].x, stars[i].y, col);
  }
}

// ── COPPER SINE BARS ───────────────────────────────────────────────────────
#define N_BARS 7

void copper_draw(uint32_t t) {
  for (int i = 0; i < N_BARS; i++) {
    float ph = t * 0.022f + i * (TWO_PI / N_BARS);
    int cy = 115 + (int)(sinf(ph) * 52);   // sweeps y=63..167
    uint16_t col = c64[bar_pal[i]];
    // core bar + dimmed glow fringe above/below
    display.fillRect(0, cy - 5, 320, 10, col);
    display.fillRect(0, cy - 7, 320,  2, dim565(col, 1));
    display.fillRect(0, cy + 5, 320,  2, dim565(col, 1));
    display.fillRect(0, cy - 9, 320,  2, dim565(col, 2));
    display.fillRect(0, cy + 7, 320,  2, dim565(col, 2));
  }
}

// ── TITLE BAR ─────────────────────────────────────────────────────────────
const char* TITLE = "* PICODVI *";   // 11 chars × 18px (size 3) = 198px
const int TITLE_TX = (320 - 11 * 18) / 2;  // 61

void title_draw(uint32_t t) {
  display.drawFastHLine(0,  5, 320, c64[6]);   // blue rule above
  display.drawFastHLine(0, 37, 320, c64[6]);   // blue rule below
  for (int i = 0; i < 11; i++) {
    uint16_t col = c64[title_wave[(i + t / 6) % 10]];
    display.drawChar(TITLE_TX + i * 18, 8, TITLE[i], col, 0x0000, 3);
  }
}

// ── SINE TEXT SCROLLER ─────────────────────────────────────────────────────
const char* MSG =
  "* EAT MORE TREES * MOMMA SAID IT WAS FOR MEEEE * "
  "IT'S A BEAUTIFUL DAY UNLESS YOU ARE A BIRD BUILDING A NEST * "
  "SORRY! * PICODVI DEMO ON RP2040 * GREETINGS TO ALL *   ";

int  scroll_x   = 320;
int  msg_len    = 0;

void scroll_draw(uint32_t t) {
  for (int i = 0; i < msg_len; i++) {
    int cx = scroll_x + i * 12;
    if (cx + 12 < 0 || cx >= 320) continue;
    int cy = 200 + (int)(sinf(t * 0.09f + i * 0.38f) * 13);
    uint16_t col = c64[bright[(i + t / 8) & 7]];
    display.drawChar(cx, cy, MSG[i], col, 0x0000, 2);
  }
  if (--scroll_x < -(msg_len * 12)) scroll_x = 320;
}

// ── MAIN ───────────────────────────────────────────────────────────────────
uint32_t frame = 0;

void setup() {
  if (!display.begin()) {
    pinMode(LED_BUILTIN, OUTPUT);
    for (;;) digitalWrite(LED_BUILTIN, (millis() / 500) & 1);
  }
  msg_len = strlen(MSG);
  stars_init();
  display.fillScreen(0x0000);
}

void loop() {
  display.fillScreen(0x0000);
  stars_draw();
  copper_draw(frame);
  title_draw(frame);
  scroll_draw(frame);
  frame++;
}
