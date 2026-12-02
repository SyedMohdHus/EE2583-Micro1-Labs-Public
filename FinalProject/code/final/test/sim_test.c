/* PC simulation of the lock: fake IR frames, button and time; checks results
 * and dumps the OLED as PGM images.  gcc -DSIM -I. -Itest test/sim_test.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim_xc.h"
intcon_t INTCONbits; t1con_t T1CONbits; porta_t PORTAbits = {1, 1};
latc_t LATCbits; trisb_t TRISBbits; trisc_t TRISCbits; pir1_t PIR1bits = {1};
pir3_t PIR3bits; pie3_t PIE3bits; t4con_t T4CONbits;
uint8_t OPTION_REG, TMR0, TMR1H, TMR1L, T1CON, T1GCON, OSCCON, ANSELA, ANSELB, ANSELC,
  LATA, LATB, LATC, TRISA, TRISB, TRISC, WPUA, PR2, CCP1CON, CCPTMRS, CCPR1L, T2CON, T4CON, PR4, TMR4;

/* ---- OLED capture ---- */

static uint8_t fb[8][128], pg, col, ctl, nbyte;
void i2c_Init(void) {}
void i2c_Start(void) { nbyte = 0; }
void i2c_Stop(void) {}
static int slow_oled = 0;                  /* 1 = each Millis() call is 1 ms later */
void i2c_Write(unsigned char d) {
  nbyte++;
  if (nbyte == 1) return;                 /* address */
  if (nbyte == 2) { ctl = d; return; }
  if (ctl == 0x00) {
    if ((d & 0xF8) == 0xB0) pg = d & 7;
    else if (d < 0x10) col = (col & 0xF0) | d;
    else if (d < 0x20) col = (col & 0x0F) | ((d & 0x0F) << 4);
  } else { fb[pg][col & 127] = d; col++; }
}
/* ---- EEPROM ---- */
static uint8_t eeprom[256];
uint8_t EE_Read(uint8_t a) { return eeprom[a]; }
void EE_Write(uint8_t a, uint8_t v) { eeprom[a] = v; }

#include "../main.c"
void Sim_Slow(void) { if (slow_oled) ms_ticks++; }
#define SSD1306_Font8x8 FONT8

#define NEC(c)  ((((uint32_t)(uint8_t)~(c)) << 24) | ((uint32_t)(c) << 16) | 0xFF00UL)
/* ---- time + IR edges ---- */
static uint64_t now_us = 0, t1_zero = 0;
#define MAXE 20000
static uint64_t edge_t[MAXE]; static int edge_n = 0, edge_i = 0;
static int cmp64(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
static void add_frame(uint64_t t, const int *d, int n) {  /* d: mark, space, ... */
  for (int i = 0; i <= n; i++) { edge_t[edge_n++] = t; if (i < n) t += d[i]; }
  qsort(edge_t + edge_i, edge_n - edge_i, sizeof edge_t[0], cmp64);
}
static int ir_level(uint64_t t) {         /* 0 during marks; edges come in pairs per frame */
  (void)t; return (edge_i & 1) ? 0 : 1;
}
static void edge_isr(void) {
  uint64_t el = now_us - t1_zero;
  if (el > 65535) el &= 0xFFFF;
  TMR1H = el >> 8; TMR1L = el & 0xFF;
  PORTAbits.RA2 = ir_level(now_us);
  int falling = PORTAbits.RA2 == 0;
  int want_rising = (OPTION_REG & 0x40) != 0;
  if (falling == !want_rising) { INTCONbits.INTF = 1; ISR(); t1_zero = now_us; }
}
static int in_wait = 0; static int64_t btn_up_at = -1;   /* let go of the button at this ms */
static void tick1(void);
void Sim_Wait(void) { PIR1bits.TMR2IF = 1; in_wait = 1; tick1(); in_wait = 0; }
static void run_ms(uint32_t ms) {
  for (uint32_t m = 0; m < ms; m++) {
    uint64_t end = now_us + 1000;
    while (edge_i < edge_n && edge_t[edge_i] < end) {
      now_us = edge_t[edge_i++]; edge_isr();
    }
    now_us = end;
    if (btn_up_at >= 0 && (int64_t)(now_us / 1000) >= btn_up_at) { PORTAbits.RA4 = 1; btn_up_at = -1; }
    PORTAbits.RA2 = ir_level(now_us);
    INTCONbits.TMR0IF = 1; ISR();
    if (!in_wait) Loop_Once();
  }
}
static void tick1(void) { run_ms(1); }
/* real-ish receiver output: marks a bit long, spaces a bit short */
#define JM 60
static int buf[200];
static void nec(uint64_t t, uint8_t addr, uint8_t cmd, int held_ms) {
  int n = 0; uint32_t v = addr | ((uint32_t)(uint8_t)~addr << 8) | ((uint32_t)cmd << 16) | ((uint32_t)(uint8_t)~cmd << 24);
  buf[n++] = 9000 + JM; buf[n++] = 4500 - JM;
  for (int i = 0; i < 32; i++) { buf[n++] = 560 + JM; buf[n++] = ((v >> i) & 1 ? 1690 : 560) - JM; }
  buf[n++] = 560 + JM;
  add_frame(t, buf, n);
  for (int r = 108000; r <= held_ms * 1000; r += 108000) {
    int rp[3] = { 9000 + JM, 2250 - JM, 560 + JM }; add_frame(t + r, rp, 3);
  }
}
/* Samsung TV: 4.5 + 4.5 ms leader, address 0x07 twice, cmd, ~cmd; while the key
   is held the WHOLE frame is sent again every 108 ms (no NEC repeat frame).
   bad = which frame number gets one bit flipped (-1 = none) */
static void samsung(uint64_t t, uint8_t cmd, int held_ms, int bad) {
  uint32_t v = 0x07 | (0x07 << 8) | ((uint32_t)cmd << 16) | ((uint32_t)(uint8_t)~cmd << 24);
  for (int f = 0, r = 0; r <= held_ms * 1000; f++, r += 108000) {
    int n = 0; uint32_t w = (f == bad) ? v ^ (1UL << 20) : v;
    buf[n++] = 4500 + JM; buf[n++] = 4500 - JM;
    for (int i = 0; i < 32; i++) { buf[n++] = 560 + JM; buf[n++] = ((w >> i) & 1 ? 1690 : 560) - JM; }
    buf[n++] = 560 + JM;
    add_frame(t + r, buf, n);
  }
}
/* Samsung TV keys 0-9, LOCK = power */
static const uint8_t SAM[11] = {0x11,0x04,0x05,0x06,0x08,0x09,0x0A,0x0C,0x0D,0x0E,0x02};
static void sony(uint64_t t, uint8_t cmd, uint8_t dev, int frames) {
  for (int f = 0; f < frames; f++) {
    int n = 0; uint16_t v = cmd | (dev << 7);
    buf[n++] = 2400 + JM; buf[n++] = 600 - JM;
    for (int i = 0; i < 12; i++) { buf[n++] = ((v >> i) & 1 ? 1200 : 600) + JM; if (i < 11) buf[n++] = 600 - JM; }
    add_frame(t + f * 45000, buf, n);
  }
}
static void rc5(uint64_t t, uint8_t addr, uint8_t cmd, int toggle) {
  /* Manchester, 889 us halves; 1 = space then mark */
  int lv[28], n = 0; uint16_t v = (3 << 12) | (toggle << 11) | (addr << 6) | cmd;
  for (int i = 13; i >= 0; i--) { int b = (v >> i) & 1; lv[n++] = b ? 0 : 1; lv[n++] = b ? 1 : 0; } /* 1 = mark */
  int d[40], m = 0, i = 1;               /* first half is idle */
  while (i < 28) { int j = i; while (j < 28 && lv[j] == lv[i]) j++; if (!(j == 28 && lv[i] == 0)) d[m++] = (j - i) * 889; i = j; }
  add_frame(t, d, m);
}
static uint64_t ms_to_us(uint32_t ms) { return (uint64_t)ms * 1000; }
static void press_at(uint32_t at_ms, uint8_t cmd) { nec(ms_to_us(at_ms), 0x00, cmd, 0); }
static uint32_t T(void) { return (uint32_t)(now_us / 1000); }
/* learn an NEC remote: digits d[0..9] + lock, one press each */
static void learn_nec(const uint8_t *d, uint8_t lock) {
  uint32_t t = T() + 500;
  for (int k = 0; k < NKEYS; k++) {
    int key = LEARN_ORDER[k]; uint8_t c = key == K_LOCK ? lock : d[key];
    press_at(t, c); t += 1200;
  }
  run_ms(t - T() + 200);
}

static void dump(const char *name) {
  char p[128]; snprintf(p, sizeof p, "out/%s.pgm", name);
  FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) fputc((fb[y / 8][x] >> (y & 7)) & 1 ? 255 : 0, f);
  fclose(f);
}
static void text_dump(void) {
  for (int p = 2; p <= 4; p++) {
    printf("   |");
    for (int c = 0; c < 16; c++) {
      char best = ' '; for (int ch = 32; ch < 127; ch++) if (!memcmp(fb[p] + c * 8, SSD1306_Font8x8[ch - 32], 8)) { best = ch; break; }
      putchar(best);
    }
    printf("|\n");
  }
}
/* is metronome bar b (0-3) filled? look at its bottom-middle pixel row 61 */
static int bar_full(int b) { return (fb[7][1 + b * 33 + 13] >> 5) & 1; }
static int fails_total = 0;
#define CHECK(c, msg) do { if (c) printf("  ok   %s\n", msg); else { printf("  FAIL %s\n", msg); fails_total++; } } while (0)
static const char *SN[] = {"LOCKED","UNLOCKED","SET","CONFIRM","LEARN","VERIFY"};

/* digit codes on the 21-key kit remote */
static const uint8_t KIT[10] = {0x16,0x0C,0x18,0x5E,0x08,0x1C,0x5A,0x42,0x52,0x4A};
/* type the code d[] with gaps g[] (ms) starting at time t; returns time of last key */
static uint32_t type(uint32_t t, const int *d, const int *g, int n) {
  for (int i = 0; i < n; i++) { if (i) t += g[i]; press_at(t, KIT[d[i]]); }
  return t;
}

/* latch and LEDs must always agree */
static int latch_locked(void) { return CCPR1L == (SERVO_LOCK >> 2) && LATCbits.LATC1 == 1 && LATCbits.LATC0 == 0; }
static int latch_open(void)   { return CCPR1L == (SERVO_UNLOCK >> 2) && LATCbits.LATC0 == 1 && LATCbits.LATC1 == 0; }
static void tap(void) { PORTAbits.RA4 = 0; run_ms(100); PORTAbits.RA4 = 1; run_ms(200); }
/* default code 1, 2 bars, 2, 1 bar, 3, 3 bars, 4 (1 bar = BEAT_MS) */
static const int G0[4] = {0, 2 * BEAT_MS, 1 * BEAT_MS, 3 * BEAT_MS};

/* run ms, counting low-tone (metronome) and high-tone (event) beeps that start */
static int lo_beeps, hi_beeps;
static void run_count(uint32_t ms) {
  for (uint32_t m = 0; m < ms; m++) {
    const uint8_t *before = bz_ptr; run_ms(1);
    if (bz_ptr != before && bz_ptr == BZ_TICK && PR4 == TONE_LO_PR) lo_beeps++;
    if (bz_ptr != before && bz_ptr == BZ_KEY && PR4 == TONE_HI_PR) hi_beeps++;
  }
}

int main(void) {
  int code[4] = {1, 2, 3, 4};
  Setup();
  run_ms(1000);
  printf("Boot: state %s, servo %u\n", SN[state], CCPR1L);
  CHECK(state == ST_LEARN && latch_locked(), "power-up starts with remote setup, latch shut, red LED");
  run_ms(31000);
  CHECK(state == ST_LEARN, "setup doesn't give up while no remote is saved");
  slow_oled = 1;   /* code takes time, like on the board */
  { uint32_t t0 = T() + 300; press_at(t0, KIT[1]); run_ms(1000);
    CHECK(state == ST_LEARN && learn_i == 1, "slow code (clock moves during a handler): after 1, stays on Press 2 (stale clock bug)"); }
  slow_oled = 0;
  { uint32_t t0 = T() + 300; press_at(t0, KIT[2]); press_at(t0 + 600, KIT[2]); run_ms(1200);
    CHECK(learn_i == 2, "pressing 2 twice out of habit still only counts once"); }
  { uint32_t t = T() + 300;
    for (int k = 2; k < NKEYS; k++) { int key = LEARN_ORDER[k]; press_at(t, key == K_LOCK ? 0x0D : KIT[key]); t += 1200; }
    run_ms(t - T() + 200); }
  CHECK(state == ST_SET && latch_locked(), "after the remote: code setup, still locked");
  dump("0_setcode"); text_dump();

  /* set code 1 . . 2 . 3 . . . 4 at 2 s bars, then confirm it */
  { uint32_t last = type(T() + 500, code, G0, 4); run_ms(last - T() + 300); dump("1_setting"); text_dump();
    tap(); CHECK(state == ST_CONFIRM && nw_len == 4 && nw_gap[1] == 2 && nw_gap[2] == 1 && nw_gap[3] == 3, "code recorded, gaps in bars"); }
  { uint32_t last = type(T() + 1000, code, G0, 4); run_ms(last - T() + 1100);
    CHECK(state == ST_LOCKED && latch_locked(), "confirmed -> LOCKED, red LED"); dump("2_locked"); }

  /* exact rhythm opens; metronome ticks with the low tone while typing */
  { lo_beeps = hi_beeps = 0; uint32_t last = type(T() + 500, code, G0, 4);
    run_count(last - T() + 300); dump("3_entering"); text_dump();
    printf("  beeps while typing: %d key (high), %d metronome (low)\n", hi_beeps, lo_beeps);
    CHECK(hi_beeps == 4 && lo_beeps == 6, "4 keys beep high, 6 bars tick low");
    run_ms(500); CHECK(state == ST_LOCKED, "not open before the 1 s wait");
    run_ms(500); CHECK(state == ST_UNLOCKED && latch_open(), "right code opens, green LED"); dump("4_unlocked"); }
  tap(); CHECK(state == ST_LOCKED && latch_locked(), "button tap locks, red LED");

  /* sloppy rhythm within 0.7 s */
  { int g[4] = {0, 2 * BEAT_MS + 600, BEAT_MS - 550, 3 * BEAT_MS + 650}; uint32_t last = type(T() + 3000, code, g, 4);
    run_ms(last - T() + 1100); CHECK(state == ST_UNLOCKED && latch_open(), "sloppy rhythm (within 0.7 s) still opens"); }
  tap();

  /* wrong codes: never a lockout */
  for (int k = 0; k < 6; k++) {
    int g[4] = {0, BEAT_MS, BEAT_MS, 3 * BEAT_MS}; uint32_t last = type(T() + 1000, code, g, 4);
    run_ms(last - T() + 1100);
  }
  CHECK(state == ST_LOCKED && latch_locked(), "6 wrong codes: still locked, no lockout"); dump("5_wrong"); text_dump();
  { int g[4] = {0, 2 * BEAT_MS + 800, BEAT_MS, 3 * BEAT_MS}; uint32_t last = type(T() + 500, code, g, 4);
    run_ms(last - T() + 1100); CHECK(state == ST_LOCKED, "gap 0.8 s off = wrong"); }
  { int c2[4] = {1, 2, 5, 4}; uint32_t last = type(T() + 500, c2, G0, 4);
    run_ms(last - T() + 1100); CHECK(state == ST_LOCKED, "wrong key = wrong"); }
  { uint32_t last = type(T() + 300, code, G0, 4);
    run_ms(last - T() + 1100); CHECK(state == ST_UNLOCKED && latch_open(), "right code opens right after wrong ones"); }
  tap();

  /* half code times out */
  { uint32_t last = type(T() + 500, code, G0, 2); run_ms(last - T() + ENTRY_TIMEOUT_MS + 200);
    CHECK(state == ST_LOCKED && en_n == 0, "half code times out"); }

  /* held keys */
  { uint32_t t = T() + 500; nec(ms_to_us(t), 0, KIT[1], 600); nec(ms_to_us(t + 2 * BEAT_MS), 0, KIT[2], 400);
    press_at(t + 3 * BEAT_MS, KIT[3]); press_at(t + 6 * BEAT_MS, KIT[4]);
    run_ms(t + 6 * BEAT_MS - T() + 1100); CHECK(state == ST_UNLOCKED, "holding a key counts as one press"); }

  /* LOCK key locks */
  { press_at(T() + 200, 0x0D); run_ms(600); CHECK(state == ST_LOCKED && latch_locked(), "remote LOCK key locks"); }

  /* power cycle: remote setup, keep saved remote with a tap, keep code with a tap */
  Setup(); run_ms(1000);
  CHECK(state == ST_LEARN && latch_locked(), "power-up again: remote setup first");
  tap(); CHECK(state == ST_SET && keytab[1][0] == NEC(KIT[1]), "tap = keep saved remote, then code setup");
  tap(); CHECK(state == ST_LOCKED && pw_len == 4 && latch_locked(), "tap = keep saved code, locked");
  { uint32_t last = type(T() + 500, code, G0, 4); run_ms(last - T() + 1100); CHECK(state == ST_UNLOCKED, "saved code still opens"); }
  tap();

  /* power cycle with a Samsung-code universal remote and a new code 7 . 5 .. 9 */
  Setup(); run_ms(1000);
  { uint32_t t = T() + 500;
    for (int k = 0; k < NKEYS; k++) {
      int key = LEARN_ORDER[k];
      samsung(ms_to_us(t), SAM[key], 200, -1);     /* held a bit: frames every 108 ms */
      if (key == 1) samsung(ms_to_us(t + 120), 0x55, 0, -1);   /* odd extra frame in the same press */
      t += 1200;
      if (k == 0) { run_ms(t - T()); CHECK(learn_i == 1 && keytab[1][0] != 0, "one press of 1 (held, plus an odd extra frame) = 1 learned, asks for 2"); }
    }
    run_ms(t - T() + 200);
    CHECK(state == ST_SET, "Samsung remote learned at power-up, one press per key");
    int dup = 0; for (int a = 0; a < NKEYS; a++) for (int b = a + 1; b < NKEYS; b++) if (keytab[a][0] == keytab[b][0]) dup = 1;
    CHECK(!dup, "every Samsung key got its own code"); }
  { int nc[3] = {7, 5, 9}, g[3] = {0, BEAT_MS + 300, 2 * BEAT_MS - 400}; uint32_t t = T() + 500;
    for (int i = 0; i < 3; i++) { t += g[i]; samsung(ms_to_us(t), SAM[nc[i]], 0, -1); }
    run_ms(t - T() + SET_END_MS + 200);
    CHECK(state == ST_CONFIRM && nw_len == 3 && nw_gap[1] == 1 && nw_gap[2] == 2, "new code done after the wait, rounded to bars"); }
  { int nc[3] = {7, 5, 8}, g[3] = {0, BEAT_MS, 2 * BEAT_MS}; uint32_t t = T() + 500;
    for (int i = 0; i < 3; i++) { t += g[i]; samsung(ms_to_us(t), SAM[nc[i]], 0, -1); }
    run_ms(t - T() + 1100); CHECK(state == ST_SET && pw_key[0] == 1, "confirm doesn't match: set it again, old code kept"); }
  { int nc[3] = {7, 5, 9}, g[3] = {0, BEAT_MS, 2 * BEAT_MS}; uint32_t t = T() + 500;
    for (int i = 0; i < 3; i++) { t += g[i]; samsung(ms_to_us(t), SAM[nc[i]], 0, -1); }
    run_ms(t - T() + 300); tap();
    t = T() + 500;
    for (int i = 0; i < 3; i++) { t += g[i]; samsung(ms_to_us(t), SAM[nc[i]], 0, -1); }
    run_ms(t - T() + 1100); CHECK(state == ST_LOCKED && pw_len == 3 && pw_key[2] == 9 && latch_locked(), "new code saved, locked"); }
  { uint32_t t = T() + 3000;
    samsung(ms_to_us(t), SAM[7], 300, 1);
    samsung(ms_to_us(t + 500), SAM[3], 0, 0);           /* stray garbled frame */
    samsung(ms_to_us(t + BEAT_MS), SAM[5], 0, -1);
    samsung(ms_to_us(t + 3 * BEAT_MS), SAM[9], 500, 2);
    run_ms(t + 3 * BEAT_MS - T() + 1600); CHECK(state == ST_UNLOCKED && latch_open(), "Samsung remote opens 7.5..9, garbled frames ignored"); }

  /* change code while open: right code again */
  { int nc[3] = {7, 5, 9}, g[3] = {0, BEAT_MS, 2 * BEAT_MS}; uint32_t t = T() + 1500;
    for (int i = 0; i < 3; i++) { t += g[i]; samsung(ms_to_us(t), SAM[nc[i]], 0, -1); }
    run_ms(t - T() + 1100); CHECK(state == ST_SET && latch_open(), "2nd right code while open = new code, stays open"); }
  tap(); CHECK(state == ST_UNLOCKED && latch_open(), "tap = keep code, back to open");

  /* hold 5 s while open = new remote, stays open, walk away keeps remote */
  PORTAbits.RA4 = 0; run_ms(5500); PORTAbits.RA4 = 1; run_ms(200);
  CHECK(state == ST_LEARN && latch_open(), "hold 5 s while open = remote setup, latch stays open");
  run_ms(LEARN_TIMEOUT_MS + 500);
  CHECK(state == ST_UNLOCKED && keytab[1][0] != 0, "walk away: old remote kept");
  tap(); CHECK(state == ST_LOCKED, "locked again");

  /* hold 5 s while LOCKED = pair a different remote, same code */
  { int nc[3] = {7, 5, 9}, g[3] = {0, BEAT_MS, 2 * BEAT_MS};
    PORTAbits.RA4 = 0; run_ms(5500); PORTAbits.RA4 = 1; run_ms(200);
    CHECK(state == ST_LEARN && latch_locked(), "hold 5 s while locked = remote setup, latch stays shut");
    learn_nec(KIT, 0x0D);
    CHECK(state == ST_LOCKED && latch_locked() && pw_len == 3 && keytab[1][0] == NEC(KIT[1]), "new remote saved, back to locked, code unchanged");
    uint32_t t = T() + 500;
    for (int i = 0; i < 3; i++) { t += g[i]; samsung(ms_to_us(t), SAM[nc[i]], 0, -1); }
    run_ms(t - T() + 1100); CHECK(state == ST_LOCKED, "old Samsung remote no longer opens");
    run_ms(ENTRY_TIMEOUT_MS);
    uint32_t last = type(T() + 500, nc, g, 3); run_ms(last - T() + 1100);
    CHECK(state == ST_UNLOCKED && latch_open(), "new remote opens with the same code"); }
  tap();

  /* hold 10 s while LOCKED = old code, then a new code */
  { int nc[3] = {7, 5, 9}, g[3] = {0, BEAT_MS, 2 * BEAT_MS}, bad[3] = {7, 5, 8};
    PORTAbits.RA4 = 0; run_ms(10500); PORTAbits.RA4 = 1; run_ms(200);
    CHECK(state == ST_VERIFY && latch_locked(), "hold 10 s = enter old code first, latch stays shut"); dump("7_verify"); text_dump();
    uint32_t last = type(T() + 500, bad, g, 3); run_ms(last - T() + 1100);
    CHECK(state == ST_VERIFY && latch_locked(), "wrong old code: still asking, still shut");
    last = type(T() + 500, nc, g, 3); run_ms(last - T() + 1100);
    CHECK(state == ST_SET && latch_locked(), "right old code -> set new code, still shut");
    int n2[4] = {1, 2, 3, 4}, g2[4] = {0, BEAT_MS, BEAT_MS, 2 * BEAT_MS};
    last = type(T() + 500, n2, g2, 4); run_ms(last - T() + 300); tap();
    CHECK(state == ST_CONFIRM, "new code typed");
    last = type(T() + 500, n2, g2, 4); run_ms(last - T() + 1100);
    CHECK(state == ST_LOCKED && latch_locked() && pw_len == 4 && pw_gap[3] == 2, "new code saved, back to locked");
    last = type(T() + 500, n2, g2, 4); run_ms(last - T() + 1100);
    CHECK(state == ST_UNLOCKED, "new code opens"); }
  tap();
  /* hold 10 s, then tap = cancel */
  PORTAbits.RA4 = 0; run_ms(10500); PORTAbits.RA4 = 1; run_ms(200); tap();
  CHECK(state == ST_LOCKED && latch_locked() && pw_len == 4, "hold 10 s then tap = cancelled, code kept");

  /* factory reset at power-on */
  PORTAbits.RA4 = 0; btn_up_at = T() + 3500; Setup(); run_ms(500);
  CHECK(state == ST_LEARN && pw_len == 4 && keytab[1][0] == 0 && latch_locked(), "hold 3 s at power-on = factory reset, remote setup");

  /* metronome frames */
  learn_nec(KIT, 0x0D); tap();
  run_ms(3000);
  { uint32_t t = T() + 100; press_at(t, KIT[1]); run_ms(t - T() + 150); dump("m1");
    int e1 = !bar_full(0); run_ms(BEAT_MS); dump("m2"); int b1 = bar_full(0) && !bar_full(1);
    press_at(T() + 600, KIT[2]); run_ms(600 + 150);
    CHECK(e1 && b1 && !bar_full(0), "metronome restarts on every key: bars empty, bar 1 fills 1 bar later");
    run_ms(BEAT_MS); dump("m3"); run_ms(BEAT_MS); dump("m4"); run_ms(BEAT_MS); dump("m5"); }
  printf("\n%s (%d failed)\n", fails_total ? "SOME TESTS FAILED" : "ALL TESTS PASSED", fails_total);
  return fails_total != 0;
}
