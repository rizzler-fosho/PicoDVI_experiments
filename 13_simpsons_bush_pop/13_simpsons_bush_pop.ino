// 13_simpsons_bush_pop
// Full show loop:
//   1. Homer backs into hedge (GIF, 31 × 500ms frames)
//   2. Bush EXPLODES — 16 sprite chunks fly out with physics + color cycling
//   3. Sprites bounce off each other and walls, painting the screen solid green
//      (classic screensaver DVD-logo fill effect)
//   4. Venetian-blind wipe closes the green screen to black (C64 style)
//   5. Big blocky 3-D text: "Like and Follow, nerds :)"  held 2 seconds
//   6. Loop
//
// RP2040 exploitation:
//   • core1 runs PicoDVI entirely via PIO + DMA — zero CPU cost for video.
//     core0 has 100% of its cycles for physics, fill, and rendering.
//   • rp2040.hwrand32() uses the ring oscillator (true hardware entropy)
//     so every run produces unique sprite trajectories.

#include <PicoDVI.h>
#include <AnimatedGIF.h>
#include "simpson_gif.h"

DVIGFX16  display(DVI_RES_320x240p60, adafruit_feather_dvi_cfg);
AnimatedGIF gif;

#define DISP_W  320
#define DISP_H  240
#define GIF_H   233
#define GIF_OY  ((DISP_H - GIF_H) / 2)   // = 3 px vertical centering

// ── Sprite config ─────────────────────────────────────────────────────
#define SPR_W        12
#define SPR_H        12
#define NUM_SPRITES  16
#define GRAVITY      0.58f
#define BOUNCE_DAMP  0.36f

// RGB565 explosion palette: green → yellow → orange → red → magenta → white → cyan
static const uint16_t EXPL_PAL[] = {
  0x2D00,  // deep hedge green (launch color)
  0x5DC0,  // mid green
  0xAFE5,  // yellow-green
  0xFFE0,  // yellow
  0xFD20,  // orange
  0xFB00,  // dark orange
  0xF800,  // red
  0xF81F,  // magenta
  0xFFFF,  // white flash
  0x07FF,  // cyan
  0xFFE0,  // yellow (falling back down)
  0xFD20,  // orange
  0xF800,  // red (landing)
};
#define N_PAL (sizeof(EXPL_PAL) / sizeof(EXPL_PAL[0]))

#define LAWN_GREEN  0x2D00   // average hedge green for erase / fill
#define DIRT_BROWN  0x8A80   // dirt patch at sprite launch origins

// Sprite source positions in GIF-pixel coords (all inside hedge, y < 90)
static const int16_t SRC[NUM_SPRITES][2] = {
  { 10, 12}, { 58,  5}, {108, 18}, {162,  8},
  {218, 14}, {272,  7}, {306, 12}, { 28, 42},
  { 82, 35}, {142, 50}, {202, 38}, {264, 44},
  { 52, 68}, {142, 62}, {230, 68}, {164, 30},
};

// ── State machine ──────────────────────────────────────────────────────
enum State { S_GIF, S_EXPLODE, S_FILL, S_FADE, S_TEXT };
static State    g_state      = S_GIF;
static int      g_tick       = 0;
static uint32_t g_text_start = 0;

// ── Sprite state ───────────────────────────────────────────────────────
struct Sprite {
  float   x, y, vx, vy;
  int16_t px, py;       // previous position; -999 = skip first erase
  uint8_t cidx, ctick;
  bool    active;
};
static Sprite sprites[NUM_SPRITES];

// ── RP2040 hardware entropy ────────────────────────────────────────────
static float hw_randf(float lo, float hi) {
  return lo + ((rp2040.hwrand32() & 0xFFFF) / 65535.0f) * (hi - lo);
}

// ── Framebuffer helper ─────────────────────────────────────────────────
static void fb_rect(int x, int y, int w, int h, uint16_t c) {
  uint16_t *fb = display.getBuffer();
  int r1 = max(0, y),  r2 = min(DISP_H, y + h);
  int c1 = max(0, x),  c2 = min(DISP_W, x + w);
  for (int row = r1; row < r2; row++) {
    uint16_t *p = fb + row * DISP_W + c1;
    for (int col = c1; col < c2; col++) *p++ = c;
  }
}

// ── GIF callback ───────────────────────────────────────────────────────
void GIFDraw(GIFDRAW *pDraw) {
  int sy = pDraw->iY + pDraw->y + GIF_OY;
  if (sy < 0 || sy >= DISP_H) return;
  uint16_t *fb  = display.getBuffer();
  uint8_t  *src = pDraw->pPixels;
  uint16_t *pal = pDraw->pPalette;
  int ox = pDraw->iX;
  int cl = max(0, -ox), cr = min((int)pDraw->iWidth, DISP_W - ox);
  if (cl >= cr) return;
  uint16_t *dst = fb + sy * DISP_W + ox + cl;
  src += cl;
  if (pDraw->ucHasTransparency) {
    uint8_t t = pDraw->ucTransparent;
    for (int x = cl; x < cr; x++, src++, dst++)
      if (*src != t) *dst = pal[*src];
  } else {
    for (int x = cl; x < cr; x++, src++, dst++)
      *dst = pal[*src];
  }
}

// ═══════════════════════════════════════════════════════════════════════
// PHASE 1 — EXPLOSION
// ═══════════════════════════════════════════════════════════════════════
static void begin_explosion() {
  for (int i = 0; i < NUM_SPRITES; i++) {
    int gx = SRC[i][0], gy = SRC[i][1] + GIF_OY;
    fb_rect(gx, gy, SPR_W, SPR_H, DIRT_BROWN);
    sprites[i].x      = (float)gx;
    sprites[i].y      = (float)gy;
    sprites[i].vx     = hw_randf(-4.8f,  4.8f);
    sprites[i].vy     = hw_randf(-11.5f, -6.5f);
    sprites[i].px     = -999;
    sprites[i].py     = -999;
    sprites[i].cidx   = (uint8_t)((i * 3) % N_PAL);
    sprites[i].ctick  = 0;
    sprites[i].active = true;
  }
  g_state = S_EXPLODE;
}

static void step_explosion() {
  bool any = false;

  // Erase old sprite positions
  for (int i = 0; i < NUM_SPRITES; i++)
    if (sprites[i].active)
      fb_rect(sprites[i].px, sprites[i].py, SPR_W, SPR_H, LAWN_GREEN);

  // Restore brown source patches (erase may have grazed them)
  for (int i = 0; i < NUM_SPRITES; i++)
    fb_rect(SRC[i][0], SRC[i][1] + GIF_OY, SPR_W, SPR_H, DIRT_BROWN);

  // Physics + redraw
  for (int i = 0; i < NUM_SPRITES; i++) {
    if (!sprites[i].active) continue;
    any = true;

    sprites[i].vy += GRAVITY;
    sprites[i].x  += sprites[i].vx;
    sprites[i].y  += sprites[i].vy;

    if (sprites[i].y + SPR_H >= DISP_H) {
      sprites[i].y   = (float)(DISP_H - SPR_H);
      sprites[i].vy *= -BOUNCE_DAMP;
      if (fabsf(sprites[i].vy) < 0.9f) {
        fb_rect((int)sprites[i].x, (int)sprites[i].y,
                SPR_W, SPR_H, EXPL_PAL[sprites[i].cidx]);
        sprites[i].active = false;
        continue;
      }
    }
    if (sprites[i].x + SPR_W < -4 || sprites[i].x > DISP_W + 4) {
      sprites[i].active = false;
      continue;
    }

    float spd = fabsf(sprites[i].vy) + fabsf(sprites[i].vx) * 0.5f;
    int thresh = (spd > 8.0f) ? 1 : (spd > 4.0f) ? 2 : 3;
    if (++sprites[i].ctick >= thresh) {
      sprites[i].ctick = 0;
      sprites[i].cidx  = (sprites[i].cidx + 1) % N_PAL;
    }
    sprites[i].px = (int16_t)sprites[i].x;
    sprites[i].py = (int16_t)sprites[i].y;
    fb_rect(sprites[i].px, sprites[i].py, SPR_W, SPR_H, EXPL_PAL[sprites[i].cidx]);
  }

  if (!any) {
    delay(500);
    // Re-launch all sprites as screensaver fill-balls
    for (int i = 0; i < NUM_SPRITES; i++) {
      if (sprites[i].x < 0 || sprites[i].x > DISP_W - SPR_W)
        sprites[i].x = (float)(rp2040.hwrand32() % (DISP_W - SPR_W));
      if (sprites[i].y < 0 || sprites[i].y > DISP_H - SPR_H)
        sprites[i].y = (float)(DISP_H - SPR_H - 4);
      sprites[i].vx    = hw_randf(-5.5f, 5.5f);
      sprites[i].vy    = hw_randf(-6.0f, -2.5f);   // burst upward to spread
      if (fabsf(sprites[i].vx) < 1.5f)
        sprites[i].vx = (sprites[i].vx >= 0.f) ? 1.5f : -1.5f;
      sprites[i].active = true;
      sprites[i].px     = (int16_t)sprites[i].x;
      sprites[i].py     = (int16_t)sprites[i].y;
    }
    g_tick  = 0;
    g_state = S_FILL;
  }
}

// ═══════════════════════════════════════════════════════════════════════
// PHASE 2 — FILL SCREEN GREEN  (screensaver bounce)
// ═══════════════════════════════════════════════════════════════════════
#define FILL_FRAMES 130   // ~3.6 s at 28 ms/frame

static void step_fill() {
  for (int i = 0; i < NUM_SPRITES; i++) {
    sprites[i].x += sprites[i].vx;
    sprites[i].y += sprites[i].vy;

    // Wall bounce — elastic, no damping (perpetual screensaver motion)
    if (sprites[i].x < 0)              { sprites[i].x  = 0;              sprites[i].vx =  fabsf(sprites[i].vx); }
    if (sprites[i].x + SPR_W > DISP_W) { sprites[i].x = DISP_W - SPR_W; sprites[i].vx = -fabsf(sprites[i].vx); }
    if (sprites[i].y < 0)              { sprites[i].y  = 0;              sprites[i].vy =  fabsf(sprites[i].vy); }
    if (sprites[i].y + SPR_H > DISP_H) { sprites[i].y = DISP_H - SPR_H; sprites[i].vy = -fabsf(sprites[i].vy); }

    // Paint green trail — no erase, this IS the fill
    fb_rect((int)sprites[i].x, (int)sprites[i].y, SPR_W, SPR_H, LAWN_GREEN);
  }

  // Sprite-sprite elastic collisions: swap velocity component on the overlap axis
  for (int i = 0; i < NUM_SPRITES; i++) {
    for (int j = i + 1; j < NUM_SPRITES; j++) {
      float dx = sprites[j].x - sprites[i].x;
      float dy = sprites[j].y - sprites[i].y;
      if (fabsf(dx) < SPR_W && fabsf(dy) < SPR_H) {
        if (fabsf(dx) >= fabsf(dy)) {
          float t = sprites[i].vx; sprites[i].vx = sprites[j].vx; sprites[j].vx = t;
          float sep = (SPR_W - fabsf(dx)) * 0.5f + 0.5f;
          if (dx > 0) { sprites[i].x -= sep; sprites[j].x += sep; }
          else        { sprites[i].x += sep; sprites[j].x -= sep; }
        } else {
          float t = sprites[i].vy; sprites[i].vy = sprites[j].vy; sprites[j].vy = t;
          float sep = (SPR_H - fabsf(dy)) * 0.5f + 0.5f;
          if (dy > 0) { sprites[i].y -= sep; sprites[j].y += sep; }
          else        { sprites[i].y += sep; sprites[j].y -= sep; }
        }
      }
    }
  }

  if (++g_tick >= FILL_FRAMES) {
    fb_rect(0, 0, DISP_W, DISP_H, LAWN_GREEN);  // flood-fill any gaps before fade
    g_tick  = 0;
    g_state = S_FADE;
  }
}

// ═══════════════════════════════════════════════════════════════════════
// PHASE 3 — VENETIAN-BLIND FADE TO BLACK  (C64-style wipe)
// Each of VB_BANDS horizontal bands closes from its centre outward.
// ═══════════════════════════════════════════════════════════════════════
#define VB_BANDS  10
#define VB_STEPS  12    // half-band height = DISP_H/VB_BANDS/2 = 12 px

static void step_fade() {
  const int band_h = DISP_H / VB_BANDS;   // 24 px
  const int half_h = band_h / 2;           // 12 px

  int fill_h = (g_tick + 1 <= half_h) ? g_tick + 1 : half_h;

  for (int b = 0; b < VB_BANDS; b++) {
    int center = b * band_h + half_h;
    fb_rect(0, center - fill_h, DISP_W, fill_h * 2, 0x0000);
  }

  delay(30);

  if (++g_tick >= VB_STEPS) {
    fb_rect(0, 0, DISP_W, DISP_H, 0x0000);   // guarantee fully black

    // ── Draw blocky 3-D text ────────────────────────────────────────
    // textSize(3) → 18 px wide × 24 px tall per glyph
    const char L1[] = "Like and Follow,";   // 16 chars → 288 px wide
    const char L2[] = "nerds :)";           //  8 chars → 144 px wide
    const int  CW   = 18, CH = 24, GAP = 8;
    int x1 = (DISP_W - 16 * CW) / 2;       // = 16
    int x2 = (DISP_W -  8 * CW) / 2;       // = 88
    int y1 = (DISP_H - (CH * 2 + GAP)) / 2;
    int y2 = y1 + CH + GAP;

    display.setTextSize(3);
    display.setTextWrap(false);

    // 1) Deepest shadow — C64 brown, offset (+4, +4)
    display.setTextColor(0x41C0);
    display.setCursor(x1 + 4, y1 + 4); display.print(L1);
    display.setCursor(x2 + 4, y2 + 4); display.print(L2);

    // 2) Mid shadow — C64 orange, offset (+2, +2)
    display.setTextColor(0x6A64);
    display.setCursor(x1 + 2, y1 + 2); display.print(L1);
    display.setCursor(x2 + 2, y2 + 2); display.print(L2);

    // 3) Top-left highlight — white, offset (-1, -1) for raised-edge pop
    display.setTextColor(0xFFFF);
    display.setCursor(x1 - 1, y1 - 1); display.print(L1);
    display.setCursor(x2 - 1, y2 - 1); display.print(L2);

    // 4) Main face — bright C64 yellow
    display.setTextColor(0xFFE0);
    display.setCursor(x1, y1); display.print(L1);
    display.setCursor(x2, y2); display.print(L2);
    // ────────────────────────────────────────────────────────────────

    g_text_start = millis();
    g_tick  = 0;
    g_state = S_TEXT;
  }
}

// ═══════════════════════════════════════════════════════════════════════
// Arduino entry points
// ═══════════════════════════════════════════════════════════════════════
void setup() {
  if (!display.begin()) {
    pinMode(LED_BUILTIN, OUTPUT);
    for (;;) digitalWrite(LED_BUILTIN, (millis() / 500) & 1);
  }
  gif.begin(GIF_PALETTE_RGB565_LE);
  gif.open((uint8_t*)simpson_gif, simpson_gif_len, GIFDraw);
}

void loop() {
  switch (g_state) {

    case S_GIF:
      if (!gif.playFrame(false, NULL)) {
        delay(600);          // hold on empty-hedge last frame
        begin_explosion();
      }
      break;

    case S_EXPLODE:
      step_explosion();
      delay(32);             // ~30 fps
      break;

    case S_FILL:
      step_fill();
      delay(28);             // ~35 fps
      break;

    case S_FADE:
      step_fade();           // has delay(30) inside each step
      break;

    case S_TEXT:
      if ((long)(millis() - g_text_start) >= 2000) {
        gif.reset();
        g_state = S_GIF;
      }
      break;
  }
}
