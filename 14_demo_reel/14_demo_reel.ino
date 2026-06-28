// 14_demo_reel
// Cycles through 9 visual demos, 15 seconds each — auto-advancing, loops forever.
//
// Demo order:
//   0  Gradient worms  — 20 hue-cycling balls with trail fade
//   1  Hex swirl       — hexagon bitmap constellation
//   2  Circle wub      — orbit of colored spinning circles
//   3  Boop / iris     — 50-ball concentric iris pulse
//   4  Simplex noise   — noise-loop rings
//   5  C64 demo        — starfield + copper bars + sine text scroller
//   6  Acid warp       — live psychedelic interference patterns (250 MHz)
//   7  Adventure GIF   — adventure2.gif + C64 ticker
//   8  Simpsons GIF    — Homer backs into the hedge
//
// Omitted from reel: 05/06/07 (require TinyUSB MIDI stack),
//                    08/09 (CircuitPython, not Arduino).
//
// Flash usage: ~831 KB for the two embedded GIFs; ~2 MB total flash easily fits.
// RAM:  no idx_buf — acidwarp patterns are computed live at 250 MHz (~5 ms/frame).

#include <PicoDVI.h>
#include <AnimatedGIF.h>
#include "SimplexNoise.h"
#include "adventure2_gif.h"
#include "simpson_gif.h"

DVIGFX16   display(DVI_RES_320x240p60, adafruit_feather_dvi_cfg);
AnimatedGIF the_gif;

static int16_t  dw, dh;

// ── Demo scheduler ────────────────────────────────────────────────────────────
#define DEMO_DURATION_MS  15000UL
#define NUM_DEMOS         9
static int      g_demo       = 0;
static uint32_t g_demo_start = 0;

// ═════════════════════════════════════════════════════════════════════════════
// SHARED UTILITIES
// ═════════════════════════════════════════════════════════════════════════════
static inline uint16_t RGBtoRGB565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r/8)<<11)|((g/4)<<5)|(b/8);
}
static inline void RGB565toRGB(uint8_t*r,uint8_t*g,uint8_t*b,uint16_t c){
  *b=((c&0x001F)>>0)*8; *g=((c&0x07E0)>>5)*4; *r=((c&0xF800)>>11)*8;
}
static void dim_buf16(int n) {
  uint16_t *buf = display.getBuffer();
  uint8_t r,g,b;
  for(int i=0;i<dw*dh;i++){
    RGB565toRGB(&r,&g,&b,buf[i]);
    r=max(r-n,0); g=max(g-n,0); b=max(b-n,0);
    buf[i]=RGBtoRGB565(r,g,b);
  }
}
static void hsbtorgb(uint8_t*r,uint8_t*g,uint8_t*b,uint8_t h,uint8_t s,uint8_t v){
  if(!s){*r=*g=*b=v;return;}
  uint8_t reg=h/43,fp=(h-(reg*43))*6,p=(v*(255-s))>>8,q=(v*(255-((s*fp)>>8)))>>8,t=(v*(255-((s*(255-fp))>>8)))>>8;
  switch(reg){
    case 0:*r=v;*g=t;*b=p;break;case 1:*r=q;*g=v;*b=p;break;
    case 2:*r=p;*g=v;*b=t;break;case 3:*r=p;*g=q;*b=v;break;
    case 4:*r=t;*g=p;*b=v;break;default:*r=v;*g=p;*b=q;break;
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 0 — GRADIENT WORMS  (16-bit version of 00_gradient_palette_worms)
// ═════════════════════════════════════════════════════════════════════════════
#define W_BALLS 20
#define W_SIZE  20
struct { float x,y,vx,vy; uint8_t hue; uint8_t r; } wball[W_BALLS];
static uint32_t w_last_ms;

static void worms_init() {
  for(int i=0;i<W_BALLS;i++){
    wball[i].hue = random(255);
    wball[i].r   = random(W_SIZE-8, W_SIZE+8);
    wball[i].x   = wball[i].r + random(dw - wball[i].r*2);
    wball[i].y   = wball[i].r + random(dh - wball[i].r*2);
    wball[i].vx  = 0.5f + random(20)/20.0f;
    wball[i].vy  = 0.5f + random(20)/20.0f;
  }
}
static void worms_step() {
  if(millis()-w_last_ms>16){ w_last_ms=millis(); dim_buf16(6); }
  uint8_t r,g,b;
  for(int i=0;i<W_BALLS;i++){
    hsbtorgb(&r,&g,&b, wball[i].hue++, 255, 255);
    display.fillCircle(wball[i].x, wball[i].y, wball[i].r, display.color565(r,g,b));
    wball[i].x+=wball[i].vx; wball[i].y+=wball[i].vy;
    if(wball[i].x<=wball[i].r||wball[i].x>=dw-wball[i].r) wball[i].vx*=-1;
    if(wball[i].y<=wball[i].r||wball[i].y>=dh-wball[i].r) wball[i].vy*=-1;
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 1 — HEX SWIRL  (01_hex_swirl_16bit)
// ═════════════════════════════════════════════════════════════════════════════
#define HEX_W 16
#define HEX_H 16
#define HEX_YSPACING HEX_H
PROGMEM static const uint8_t hex_bmp[(HEX_W+7)/8*HEX_H] = {
  0b00000001,0b10000000,0b00000111,0b11100000,0b00011111,0b11111000,
  0b01111111,0b11111110,0b01111111,0b11111110,0b01111111,0b11111110,
  0b01111111,0b11111110,0b01111111,0b11111110,0b01111111,0b11111110,
  0b01111111,0b11111110,0b01111111,0b11111110,0b01111111,0b11111110,
  0b01111111,0b11111110,0b00011111,0b11111000,0b00000111,0b11100000,
  0b00000001,0b10000000,
};
static float hs_bm_x, hs_bm_y;
static uint32_t hs_last_ms;

static void hexswirl_init() { hs_bm_x=hs_bm_y=0; hs_last_ms=0; }
static void hexswirl_step() {
  if(millis()-hs_last_ms>16){ hs_last_ms=millis(); dim_buf16(8); }
  float t = millis()/1000.0f;
  hs_bm_x = sinf(t)*100; hs_bm_y = cosf(t)*100;
  int16_t cx = (int16_t)(hs_bm_x + (dw-HEX_W)/2);
  int16_t cy = (int16_t)(hs_bm_y + (dh-HEX_H)/2);
  uint8_t steps = min((dh-HEX_H)/HEX_YSPACING, dw/HEX_W-1)/2;
  display.drawBitmap(cx,cy,hex_bmp,HEX_W,HEX_H,0xFFFF);
  for(uint8_t a=0;a<=steps;a++){
    for(uint8_t b=1;b<=steps;b++){
      display.drawBitmap(cx+(a+b)*HEX_W/2, cy+(a-b)*HEX_YSPACING, hex_bmp,HEX_W,HEX_H,
        display.color565(255,255-255*a/steps,255-255*b/steps));
      display.drawBitmap(cx-b*HEX_W+a*HEX_W/2, cy-a*HEX_YSPACING, hex_bmp,HEX_W,HEX_H,
        display.color565(255-255*b/steps,255,255-255*a/steps));
      display.drawBitmap(cx-a*HEX_W+b*HEX_W/2, cy+b*HEX_YSPACING, hex_bmp,HEX_W,HEX_H,
        display.color565(255-255*a/steps,255-255*b/steps,255));
    }
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 2 — CIRCLE WUB  (02_circle_wub_16bit, hardcoded params)
// ═════════════════════════════════════════════════════════════════════════════
static int     cw_num  = 8, cw_curr = 0;
static uint8_t cw_hue  = 0, cw_sat  = 200;
static uint32_t cw_last_ms, cw_last_hue_ms;

static void circlewub_init() { cw_curr=0; cw_hue=0; cw_last_ms=cw_last_hue_ms=0; }
static void circlewub_step() {
  uint8_t r,g,b;
  if(millis()-cw_last_ms>30){ cw_last_ms=millis(); dim_buf16(4); }
  if(millis()-cw_last_hue_ms>100){ cw_last_hue_ms=millis(); cw_hue++; }
  float ball_mod = 15.0f;
  int circler = 15 + (int)(sinf(millis()/5700.0f)*2);
  int spacingr = 25 + (int)(ball_mod*5);
  float bx = sinf(millis()/700.0f + cw_curr*(6.28f/cw_num)) * spacingr;
  float by = cosf(millis()/700.0f + cw_curr*(6.28f/cw_num)) * spacingr;
  hsbtorgb(&r,&g,&b, cw_hue+(cw_curr*256/cw_num), cw_sat, 255);
  display.fillCircle(dw/2+bx, dh/2+by, circler, display.color565(r,g,b));
  cw_curr = (cw_curr+1) % cw_num;
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 3 — BOOP / IRIS  (03_boop)
// ═════════════════════════════════════════════════════════════════════════════
#define BP_BALLS 50
static int     bp_curr = 0;
static uint8_t bp_hue  = 0, bp_sat = 200;
static uint32_t bp_last_ms, bp_last_hue_ms;

static void boop_init() { bp_curr=0; bp_hue=0; bp_last_ms=bp_last_hue_ms=0; }
static void boop_step() {
  uint8_t r,g,b;
  if(millis()-bp_last_ms>30){ bp_last_ms=millis(); dim_buf16(4); }
  if(millis()-bp_last_hue_ms>100){ bp_last_hue_ms=millis(); bp_hue++; }
  float ball_mod = 25.0f*(0.5f+sinf(millis()/1000.0f));
  int spacingr = 25 + (int)(ball_mod*5);
  float bx = sinf(millis()/1700.0f + bp_curr*(6.28f/BP_BALLS))*spacingr;
  float by = cosf(millis()/1700.0f + bp_curr*(6.28f/BP_BALLS))*spacingr;
  hsbtorgb(&r,&g,&b, bp_hue+(bp_curr*256/BP_BALLS), bp_sat, 255);
  display.fillCircle(dw/2+bx, dh/2+by, 15, display.color565(r,g,b));
  bp_curr = (bp_curr+1) % BP_BALLS;
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 4 — SIMPLEX NOISE  (04_snoise)
// ═════════════════════════════════════════════════════════════════════════════
static SimplexNoise sn_noise;
static float   sn_phase = 0;
static uint8_t sn_hue   = 0;
static uint32_t sn_last_ms, sn_last_hue_ms;

static void snoise_init() { sn_phase=0; sn_hue=0; sn_last_ms=sn_last_hue_ms=0; }
static void snoise_step() {
  uint8_t r,g,b;
  if(millis()-sn_last_ms>30){ sn_last_ms=millis(); dim_buf16(8); }
  if(millis()-sn_last_hue_ms>100){ sn_last_hue_ms=millis(); sn_hue++; }
  float cx=dw/2.0f, cy=dh/2.0f;
  for(float a=0; a<TWO_PI; a+=0.1f){
    float xoff = 10+(1+cosf(a+sn_phase))*35;
    float yoff = 10+(1+sinf(a+sn_phase))*35;
    float br = (1+sn_noise.noise(xoff,yoff))*50+10;
    hsbtorgb(&r,&g,&b, sn_hue, 255, 255);
    display.fillCircle(cx+br*cosf(a), cy+br*sinf(a), 5, display.color565(r,g,b));
  }
  sn_phase += 0.015f;
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 5 — C64 DEMO  (11_c64_demo)
// ═════════════════════════════════════════════════════════════════════════════
static const uint16_t c64pal[] = {
  0x0000,0xFFFF,0x69A5,0x7536,0x69F0,0x5C68,0x314F,0xBE2D,
  0x6A64,0x41C0,0x9B2B,0x4228,0x6B6D,0x9E90,0x6AF6,0x94B2,
};
static const uint8_t c64_bright[]     = {1,7,3,13,14,15,10,8};
static const uint8_t c64_titlewave[]  = {6,14,3,1,7,8,1,3,14,6};
static const uint8_t c64_barcols[]    = {7,3,5,14,13,8,4};

static inline uint16_t dim565(uint16_t c, uint8_t sh) {
  return (((c>>11)&0x1F)>>sh)<<11|(((c>>5)&0x3F)>>sh)<<5|((c&0x1F)>>sh);
}

#define C64_NSTARS 80
struct C64Star { int16_t x,y; uint8_t spd; } c64stars[C64_NSTARS];

static const char c64_TITLE[] = "* PICODVI *";
static const char c64_MSG[] =
  "* EAT MORE TREES * MOMMA SAID IT WAS FOR MEEEE * "
  "IT'S A BEAUTIFUL DAY UNLESS YOU ARE A BIRD BUILDING A NEST * "
  "SORRY! * PICODVI DEMO REEL ON RP2040 * GREETINGS TO ALL *   ";
static int     c64_scroll_x, c64_msg_len;
static uint32_t c64_frame;

static void c64_init() {
  display.fillScreen(c64pal[0]);
  for(int i=0;i<C64_NSTARS;i++){
    c64stars[i].x=random(320); c64stars[i].y=random(240); c64stars[i].spd=1+random(3);
  }
  c64_scroll_x = 320;
  c64_msg_len  = strlen(c64_MSG);
  c64_frame    = 0;
}
static void c64_step() {
  uint32_t t = c64_frame;
  display.fillScreen(c64pal[0]);
  // stars
  for(int i=0;i<C64_NSTARS;i++){
    if(--c64stars[i].x<0){ c64stars[i].x=319; c64stars[i].y=random(240); }
    uint16_t col = c64stars[i].spd==1?c64pal[11]:c64stars[i].spd==2?c64pal[15]:c64pal[1];
    display.drawPixel(c64stars[i].x, c64stars[i].y, col);
  }
  // copper bars
  for(int i=0;i<7;i++){
    float ph = t*0.022f+i*(TWO_PI/7);
    int cy = 115+(int)(sinf(ph)*52);
    uint16_t col = c64pal[c64_barcols[i]];
    display.fillRect(0,cy-5,320,10,col);
    display.fillRect(0,cy-7,320,2,dim565(col,1)); display.fillRect(0,cy+5,320,2,dim565(col,1));
    display.fillRect(0,cy-9,320,2,dim565(col,2)); display.fillRect(0,cy+7,320,2,dim565(col,2));
  }
  // title
  display.drawFastHLine(0,5,320,c64pal[6]); display.drawFastHLine(0,37,320,c64pal[6]);
  for(int i=0;i<11;i++){
    display.drawChar(61+i*18,8,c64_TITLE[i],c64pal[c64_titlewave[(i+t/6)%10]],0x0000,3);
  }
  // sine scroller
  for(int i=0;i<c64_msg_len;i++){
    int cx = c64_scroll_x+i*12;
    if(cx+12<0||cx>=320) continue;
    int cy = 200+(int)(sinf(t*0.09f+i*0.38f)*13);
    display.drawChar(cx,cy,c64_MSG[i],c64pal[c64_bright[(i+t/8)&7]],0x0000,2);
  }
  if(--c64_scroll_x<-(c64_msg_len*12)) c64_scroll_x=320;
  c64_frame++;
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 6 — ACID WARP  (12_acidwarp — live pattern render, no idx_buf)
// ═════════════════════════════════════════════════════════════════════════════
// Acidwarp LUTs (flash)
#define AW_ANGLE_UNIT  256
#define AW_ANGLE_HALF  128
#define AW_ANGLE_QUART  64
#define AW_ANGLE_3Q    192
#define AW_FRAME_SIZE 1023
#define AW_SIN_SIZE   1024
static const int16_t AW_Sin[AW_SIN_SIZE] = {
  0,3,6,9,13,16,19,22,25,28,31,34,38,41,44,47,50,53,56,59,63,66,69,72,75,78,81,84,87,91,94,97,
  100,103,106,109,112,115,118,121,124,127,130,133,136,139,142,145,148,151,154,157,160,163,166,169,172,175,178,181,184,187,190,193,
  196,199,202,204,207,210,213,216,219,222,224,227,230,233,236,238,241,244,247,249,252,255,258,260,263,266,268,271,274,276,279,282,
  284,287,289,292,294,297,300,302,305,307,310,312,315,317,320,322,324,327,329,332,334,336,339,341,343,346,348,350,353,355,357,359,
  362,364,366,368,370,373,375,377,379,381,383,385,387,389,391,393,395,397,399,401,403,405,407,409,411,413,414,416,418,420,422,423,
  425,427,429,430,432,434,435,437,439,440,442,443,445,446,448,449,451,452,454,455,457,458,459,461,462,464,465,466,467,469,470,471,
  472,474,475,476,477,478,479,480,481,482,483,484,485,486,487,488,489,490,491,492,493,493,494,495,496,497,497,498,499,499,500,501,
  501,502,502,503,504,504,505,505,506,506,506,507,507,508,508,508,509,509,509,509,510,510,510,510,510,511,511,511,511,511,511,511,
  511,511,511,511,511,511,511,510,510,510,510,510,510,509,509,509,508,508,508,507,507,507,506,506,505,505,504,504,503,503,502,502,
  501,500,500,499,498,498,497,496,495,495,494,493,492,491,491,490,489,488,487,486,485,484,483,482,481,480,479,478,476,475,474,473,
  472,471,469,468,467,465,464,463,462,460,459,457,456,455,453,452,450,449,447,446,444,443,441,439,438,436,434,433,431,429,428,426,
  424,423,421,419,417,415,413,412,410,408,406,404,402,400,398,396,394,392,390,388,386,384,382,380,378,376,374,371,369,367,365,363,
  360,358,356,354,351,349,347,345,342,340,338,335,333,330,328,326,323,321,318,316,313,311,308,306,303,301,298,296,293,291,288,285,
  283,280,278,275,272,270,267,264,262,259,256,253,251,248,245,242,240,237,234,231,229,226,223,220,217,214,212,209,206,203,200,197,
  194,191,188,186,183,180,177,174,171,168,165,162,159,156,153,150,147,144,141,138,135,132,129,126,123,120,117,114,111,107,104,101,
  98,95,92,89,86,83,80,77,73,70,67,64,61,58,55,52,49,45,42,39,36,33,30,27,24,20,17,14,11,8,5,2,
  -2,-5,-8,-11,-14,-17,-20,-24,-27,-30,-33,-36,-39,-42,-45,-49,-52,-55,-58,-61,-64,-67,-70,-73,-77,-80,-83,-86,-89,-92,-95,-98,
  -101,-104,-107,-111,-114,-117,-120,-123,-126,-129,-132,-135,-138,-141,-144,-147,-150,-153,-156,-159,-162,-165,-168,-171,-174,-177,-180,-183,-186,-188,-191,-194,
  -197,-200,-203,-206,-209,-212,-214,-217,-220,-223,-226,-229,-231,-234,-237,-240,-242,-245,-248,-251,-253,-256,-259,-262,-264,-267,-270,-272,-275,-278,-280,-283,
  -285,-288,-291,-293,-296,-298,-301,-303,-306,-308,-311,-313,-316,-318,-321,-323,-326,-328,-330,-333,-335,-338,-340,-342,-345,-347,-349,-351,-354,-356,-358,-360,
  -363,-365,-367,-369,-371,-374,-376,-378,-380,-382,-384,-386,-388,-390,-392,-394,-396,-398,-400,-402,-404,-406,-408,-410,-412,-413,-415,-417,-419,-421,-423,-424,
  -426,-428,-429,-431,-433,-434,-436,-438,-439,-441,-443,-444,-446,-447,-449,-450,-452,-453,-455,-456,-457,-459,-460,-462,-463,-464,-465,-467,-468,-469,-471,-472,
  -473,-474,-475,-476,-478,-479,-480,-481,-482,-483,-484,-485,-486,-487,-488,-489,-490,-491,-491,-492,-493,-494,-495,-495,-496,-497,-498,-498,-499,-500,-500,-501,
  -502,-502,-503,-503,-504,-504,-505,-505,-506,-506,-507,-507,-507,-508,-508,-508,-509,-509,-509,-510,-510,-510,-510,-510,-510,-511,-511,-511,-511,-511,-511,-511,
  -511,-511,-511,-511,-511,-511,-511,-510,-510,-510,-510,-510,-509,-509,-509,-509,-508,-508,-508,-507,-507,-506,-506,-506,-505,-505,-504,-504,-503,-502,-502,-501,
  -501,-500,-499,-499,-498,-497,-497,-496,-495,-494,-493,-493,-492,-491,-490,-489,-488,-487,-486,-485,-484,-483,-482,-481,-480,-479,-478,-477,-476,-475,-474,-472,
  -471,-470,-469,-467,-466,-465,-464,-462,-461,-459,-458,-457,-455,-454,-452,-451,-449,-448,-446,-445,-443,-442,-440,-439,-437,-435,-434,-432,-430,-429,-427,-425,
  -423,-422,-420,-418,-416,-414,-413,-411,-409,-407,-405,-403,-401,-399,-397,-395,-393,-391,-389,-387,-385,-383,-381,-379,-377,-375,-373,-370,-368,-366,-364,-362,
  -359,-357,-355,-353,-350,-348,-346,-343,-341,-339,-336,-334,-332,-329,-327,-324,-322,-320,-317,-315,-312,-310,-307,-305,-302,-300,-297,-294,-292,-289,-287,-284,
  -282,-279,-276,-274,-271,-268,-266,-263,-260,-258,-255,-252,-249,-247,-244,-241,-238,-236,-233,-230,-227,-224,-222,-219,-216,-213,-210,-207,-204,-202,-199,-196,
  -193,-190,-187,-184,-181,-178,-175,-172,-169,-166,-163,-160,-157,-154,-151,-148,-145,-142,-139,-136,-133,-130,-127,-124,-121,-118,-115,-112,-109,-106,-103,-100,
  -97,-94,-91,-87,-84,-81,-78,-75,-72,-69,-66,-63,-59,-56,-53,-50,-47,-44,-41,-38,-34,-31,-28,-25,-22,-19,-16,-13,-9,-6,-3,0
};
static const uint8_t AW_EdgeAngle[AW_FRAME_SIZE+1]={
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,27,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,29,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,32
};
static const uint16_t AW_EdgeDist[AW_FRAME_SIZE+1]={
  1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1023,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1024,1025,1025,1025,1025,1025,1025,1025,1025,1025,1025,1025,1025,1025,1025,1025,1026,1026,1026,1026,1026,1026,1026,1026,1026,1026,1026,1026,1027,1027,1027,1027,1027,1027,1027,1027,1027,1027,1027,1028,1028,1028,1028,1028,1028,1028,1028,1028,1029,1029,1029,1029,1029,1029,1029,1029,1029,1030,1030,1030,1030,1030,1030,1030,1030,1030,1031,1031,1031,1031,1031,1031,1031,1032,1032,1032,1032,1032,1032,1032,1032,1033,1033,1033,1033,1033,1033,1033,1034,1034,1034,1034,1034,1034,1034,1035,1035,1035,1035,1035,1035,1036,1036,1036,1036,1036,1036,1037,1037,1037,1037,1037,1037,1038,1038,1038,1038,1038,1038,1039,1039,1039,1039,1039,1039,1040,1040,1040,1040,1040,1041,1041,1041,1041,1041,1041,1042,1042,1042,1042,1042,1043,1043,1043,1043,1043,1044,1044,1044,1044,1044,1045,1045,1045,1045,1045,1046,1046,1046,1046,1047,1047,1047,1047,1047,1048,1048,1048,1048,1048,1049,1049,1049,1049,1050,1050,1050,1050,1051,1051,1051,1051,1051,1052,1052,1052,1052,1053,1053,1053,1053,1054,1054,1054,1054,1055,1055,1055,1055,1056,1056,1056,1056,1057,1057,1057,1057,1058,1058,1058,1058,1059,1059,1059,1059,1060,1060,1060,1060,1061,1061,1061,1061,1062,1062,1062,1063,1063,1063,1063,1064,1064,1064,1064,1065,1065,1065,1066,1066,1066,1066,1067,1067,1067,1068,1068,1068,1068,1069,1069,1069,1070,1070,1070,1070,1071,1071,1071,1072,1072,1072,1073,1073,1073,1073,1074,1074,1074,1075,1075,1075,1076,1076,1076,1077,1077,1077,1078,1078,1078,1078,1079,1079,1079,1080,1080,1080,1081,1081,1081,1082,1082,1082,1083,1083,1083,1084,1084,1084,1085,1085,1085,1086,1086,1086,1087,1087,1087,1088,1088,1088,1089,1089,1089,1090,1090,1090,1091,1091,1091,1092,1092,1093,1093,1093,1094,1094,1094,1095,1095,1095,1096,1096,1096,1097,1097,1098,1098,1098,1099,1099,1099,1100,1100,1100,1101,1101,1102,1102,1102,1103,1103,1103,1104,1104,1105,1105,1105,1106,1106,1107,1107,1107,1108,1108,1108,1109,1109,1110,1110,1110,1111,1111,1112,1112,1112,1113,1113,1114,1114,1114,1115,1115,1115,1116,1116,1117,1117,1118,1118,1118,1119,1119,1120,1120,1120,1121,1121,1122,1122,1122,1123,1123,1124,1124,1124,1125,1125,1126,1126,1127,1127,1127,1128,1128,1129,1129,1130,1130,1130,1131,1131,1132,1132,1133,1133,1133,1134,1134,1135,1135,1136,1136,1136,1137,1137,1138,1138,1139,1139,1139,1140,1140,1141,1141,1142,1142,1143,1143,1143,1144,1144,1145,1145,1146,1146,1147,1147,1148,1148,1148,1149,1149,1150,1150,1151,1151,1152,1152,1153,1153,1153,1154,1154,1155,1155,1156,1156,1157,1157,1158,1158,1159,1159,1160,1160,1161,1161,1161,1162,1162,1163,1163,1164,1164,1165,1165,1166,1166,1167,1167,1168,1168,1169,1169,1170,1170,1171,1171,1172,1172,1173,1173,1174,1174,1174,1175,1175,1176,1176,1177,1177,1178,1178,1179,1179,1180,1180,1181,1181,1182,1182,1183,1183,1184,1184,1185,1185,1186,1186,1187,1188,1188,1189,1189,1190,1190,1191,1191,1192,1192,1193,1193,1194,1194,1195,1195,1196,1196,1197,1197,1198,1198,1199,1199,1200,1200,1201,1201,1202,1203,1203,1204,1204,1205,1205,1206,1206,1207,1207,1208,1208,1209,1209,1210,1210,1211,1212,1212,1213,1213,1214,1214,1215,1215,1216,1216,1217,1217,1218,1219,1219,1220,1220,1221,1221,1222,1222,1223,1223,1224,1225,1225,1226,1226,1227,1227,1228,1228,1229,1230,1230,1231,1231,1232,1232,1233,1233,1234,1235,1235,1236,1236,1237,1237,1238,1239,1239,1240,1240,1241,1241,1242,1242,1243,1244,1244,1245,1245,1246,1246,1247,1248,1248,1249,1249,1250,1250,1251,1252,1252,1253,1253,1254,1255,1255,1256,1256,1257,1257,1258,1259,1259,1260,1260,1261,1262,1262,1263,1263,1264,1264,1265,1266,1266,1267,1267,1268,1269,1269,1270,1270,1271,1272,1272,1273,1273,1274,1275,1275,1276,1276,1277,1278,1278,1279,1279,1280,1281,1281,1282,1282,1283,1284,1284,1285,1285,1286,1287,1287,1288,1288,1289,1290,1290,1291,1291,1292,1293,1293,1294,1294,1295,1296,1296,1297,1298,1298,1299,1299,1300,1301,1301,1302,1302,1303,1304,1304,1305,1306,1306,1307,1307,1308,1309,1309,1310,1311,1311,1312,1312,1313,1314,1314,1315,1316,1316,1317,1317,1318,1319,1319,1320,1321,1321,1322,1323,1323,1324,1324,1325,1326,1326,1327,1328,1328,1329,1330,1330,1331,1331,1332,1333,1333,1334,1335,1335,1336,1337,1337,1338,1339,1339,1340,1340,1341,1342,1342,1343,1344,1344,1345,1346,1346,1347,1348,1348,1349,1350,1350,1351,1352,1352,1353,1353,1354,1355,1355,1356,1357,1357,1358,1359,1359,1360,1361,1361,1362,1363,1363,1364,1365,1365,1366,1367,1367,1368,1369,1369,1370,1371,1371,1372,1373,1373,1374,1375,1375,1376,1377,1377,1378,1379,1379,1380,1381,1381,1382,1383,1383,1384,1385,1385,1386,1387,1387,1388,1389,1389,1390,1391,1392,1392,1393,1394,1394,1395,1396,1396,1397,1398,1398,1399,1400,1400,1401,1402,1402,1403,1404,1404,1405,1406,1407,1407,1408,1409,1409,1410,1411,1411,1412,1413,1413,1414,1415,1415,1416,1417,1418,1418,1419,1420,1420,1421,1422,1422,1423,1424,1424,1425,1426,1427,1427,1428,1429,1429,1430,1431,1431,1432,1433,1434,1434,1435,1436,1436,1437,1438,1438,1439,1440,1441,1441,1442,1443,1443,1444,1445,1446,1446
};

static inline long aw_sin(long a){
  if(a<0) a=-a+AW_ANGLE_HALF; a%=AW_ANGLE_UNIT; return AW_Sin[a*4];
}
#define aw_cos(a) aw_sin((a)+AW_ANGLE_QUART)

static long aw_angle(long x,long y){
  int q=1; long ang,sw;
  if((x*y)>0){ if(x<0){q=3;x=-x;y=-y;} }
  else{ if(x<0){q=2;sw=-x;x=y;y=sw;} if(y<0){q=4;sw=-y;y=x;x=sw;} }
  if(x<y) ang=y?AW_ANGLE_QUART-AW_EdgeAngle[AW_FRAME_SIZE*x/y]-1:AW_ANGLE_QUART;
  else     ang=x?AW_EdgeAngle[AW_FRAME_SIZE*y/x]:0;
  switch(q){case 1:return ang;case 2:return ang+AW_ANGLE_QUART;case 3:return ang+AW_ANGLE_HALF;}
  return ang+AW_ANGLE_3Q;
}
static long aw_dist(long x,long y){
  x=x<0?-x:x; y=y<0?-y:y;
  if(!y)return x; if(!x)return y;
  if(x<y)return AW_EdgeDist[AW_FRAME_SIZE*x/y]*y/AW_FRAME_SIZE;
  return AW_EdgeDist[AW_FRAME_SIZE*y/x]*x/AW_FRAME_SIZE;
}
static uint16_t aw_pal[256];
static uint8_t  aw_pal_t   = 0;
static int      aw_cur_pat = 0, aw_cur_pal = 3;
static uint32_t aw_last_pat_ms;

static void aw_build_palette(int type){
  switch(type&3){
    case 0: for(int i=0;i<32;i++){aw_pal[i]=((i*2)>>3)<<11;aw_pal[i+64]=(((i*2)>>2)<<5);aw_pal[i+128]=((i*2)>>3);aw_pal[i+192]=((i*2)>>3)<<11|((i*2)>>2)<<5|((i*2)>>3);} break;
    default:for(int i=0;i<256;i++){int hi=(i*6)>>8,f=(i*6)&0xFF,fi=255-f;uint8_t r,g,b;switch(hi){case 0:r=255;g=f;b=0;break;case 1:r=fi;g=255;b=0;break;case 2:r=0;g=255;b=f;break;case 3:r=0;g=fi;b=255;break;case 4:r=f;g=0;b=255;break;default:r=255;g=0;b=fi;break;}aw_pal[i]=((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3);} break;
  }
}
// 6 fast patterns to rotate through (no multi-point interference needed)
static const int AW_FAST_PATS[] = {13,12,4,14,23,32};
#define AW_NUM_FAST 6

static void aw_init(){
  aw_build_palette(3); aw_cur_pat=0; aw_pal_t=0; aw_last_pat_ms=millis();
}
static void aw_step(){
  uint16_t *fb = display.getBuffer();
  const long W=320,H=240,xc=160,yc=120;
  int pat = AW_FAST_PATS[aw_cur_pat];
  for(long _y=0;_y<H;_y++){
    long dy=_y-yc;
    for(long _x=0;_x<W;_x++){
      long dx=_x-xc, dist=aw_dist(dx,dy), ang=aw_angle(dx,dy), color;
      switch(pat){
        case 13: color=ang; break;
        case 12: color=dist; break;
        case  4: color=aw_sin(dist)/16; break;
        case 14: color=ang+aw_sin(dist*8)/32; break;
        case 23: color=aw_sin(ang*7)/32; break;
        default: color=(dy^dx); break;
      }
      long raw=((color%254)+254)%254+1;
      *fb++ = aw_pal[(raw+aw_pal_t)&0xFF];
    }
  }
  aw_pal_t++;
  if(millis()-aw_last_pat_ms>3000){
    aw_last_pat_ms=millis();
    aw_cur_pat=(aw_cur_pat+1)%AW_NUM_FAST;
    aw_cur_pal=(aw_cur_pal+1)%4;
    aw_build_palette(aw_cur_pal);
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 7 — ADVENTURE2 GIF  (10_adventure2_gif)
// ═════════════════════════════════════════════════════════════════════════════
#define ADV_OX  ((320 - 500) / 2)   // -90
#define ADV_OY  ((240 - 290) / 2)   // -25
#define ADV_TY  222   // ticker strip top

static int     adv_scroll_x;
static uint8_t adv_hue_phase;
static uint32_t adv_last_scroll_ms;

static void adv_GIFDraw(GIFDRAW *pDraw) {
  int sy = pDraw->iY + pDraw->y + ADV_OY;
  if(sy<0||sy>=ADV_TY) return;
  uint16_t *fb=display.getBuffer(), *pal=pDraw->pPalette;
  uint8_t  *src=pDraw->pPixels;
  int ox=pDraw->iX+ADV_OX;
  int cl=max(0,-ox), cr=min((int)pDraw->iWidth,320-ox);
  if(cl>=cr) return;
  uint16_t *dst=fb+sy*320+ox+cl; src+=cl;
  if(pDraw->ucHasTransparency){ uint8_t t=pDraw->ucTransparent; for(int x=cl;x<cr;x++,src++,dst++) if(*src!=t)*dst=pal[*src]; }
  else { for(int x=cl;x<cr;x++,src++,dst++) *dst=pal[*src]; }
}
static void adv_ticker(uint32_t now) {
  if(now-adv_last_scroll_ms<20) return;
  adv_last_scroll_ms=now;
  display.fillRect(0,ADV_TY,320,18,0x0000);
  int len=strlen(c64_MSG);
  for(int i=0;i<len;i++){
    int cx=adv_scroll_x+i*12;
    if(cx+12<=0||cx>=320) continue;
    display.drawChar(cx,ADV_TY+1,c64_MSG[i],c64pal[c64_bright[(i+adv_hue_phase)&7]],0x0000,2);
  }
  if(--adv_scroll_x<-(len*12)) adv_scroll_x=320;
  if(((-adv_scroll_x)&3)==0) adv_hue_phase=(adv_hue_phase+1)&7;
}
static void adv_init(){
  adv_scroll_x=320; adv_hue_phase=0; adv_last_scroll_ms=0;
  the_gif.open((uint8_t*)adventure2_gif, adventure2_gif_len, adv_GIFDraw);
}
static void adv_step(){
  if(!the_gif.playFrame(false,NULL)) the_gif.reset();
  adv_ticker(millis());
}

// ═════════════════════════════════════════════════════════════════════════════
// DEMO 8 — SIMPSONS GIF  (13_simpsons_bush_pop — GIF playback only)
// ═════════════════════════════════════════════════════════════════════════════
#define SIMP_OY ((240 - 233) / 2)

static void simp_GIFDraw(GIFDRAW *pDraw) {
  int sy=pDraw->iY+pDraw->y+SIMP_OY;
  if(sy<0||sy>=240) return;
  uint16_t *fb=display.getBuffer(), *pal=pDraw->pPalette;
  uint8_t  *src=pDraw->pPixels;
  int cl=max(0,-pDraw->iX), cr=min((int)pDraw->iWidth,320-pDraw->iX);
  if(cl>=cr) return;
  uint16_t *dst=fb+sy*320+pDraw->iX+cl; src+=cl;
  if(pDraw->ucHasTransparency){ uint8_t t=pDraw->ucTransparent; for(int x=cl;x<cr;x++,src++,dst++) if(*src!=t)*dst=pal[*src]; }
  else { for(int x=cl;x<cr;x++,src++,dst++) *dst=pal[*src]; }
}
static void simp_init(){
  the_gif.open((uint8_t*)simpson_gif, simpson_gif_len, simp_GIFDraw);
}
static void simp_step(){
  if(!the_gif.playFrame(false,NULL)) the_gif.reset();
}

// ═════════════════════════════════════════════════════════════════════════════
// MASTER CONTROLLER
// ═════════════════════════════════════════════════════════════════════════════
static void demo_init(int n) {
  the_gif.close();          // safe no-op if no GIF open
  display.fillScreen(0x0000);
  switch(n){
    case 0: worms_init();     break;
    case 1: hexswirl_init();  break;
    case 2: circlewub_init(); break;
    case 3: boop_init();      break;
    case 4: snoise_init();    break;
    case 5: c64_init();       break;
    case 6: aw_init();        break;
    case 7: adv_init();       break;
    case 8: simp_init();      break;
  }
}
static void demo_step(int n) {
  switch(n){
    case 0: worms_step();     break;
    case 1: hexswirl_step();  break;
    case 2: circlewub_step(); break;
    case 3: boop_step();      break;
    case 4: snoise_step();    break;
    case 5: c64_step();       break;
    case 6: aw_step();        break;
    case 7: adv_step();       break;
    case 8: simp_step();      break;
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// ARDUINO ENTRY POINTS
// ═════════════════════════════════════════════════════════════════════════════
void setup() {
  set_sys_clock_khz(250000, true);   // 250 MHz for acidwarp live render
  if(!display.begin()){
    pinMode(LED_BUILTIN,OUTPUT);
    for(;;) digitalWrite(LED_BUILTIN,(millis()/500)&1);
  }
  dw=display.width(); dh=display.height();
  randomSeed(analogRead(A0));
  the_gif.begin(GIF_PALETTE_RGB565_LE);
  g_demo_start = millis();
  demo_init(0);
}

void loop() {
  uint32_t now = millis();
  if(now - g_demo_start >= DEMO_DURATION_MS){
    g_demo = (g_demo+1) % NUM_DEMOS;
    g_demo_start = now;
    demo_init(g_demo);
  }
  demo_step(g_demo);
}
