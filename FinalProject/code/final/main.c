/*
 * main.c   IR Remote Rhythm Lock (final project)
 * FINAL BUILD - tested and working on the board
 *
 * The lock opens when you press the right keys on an IR remote AND keep the
 * right rhythm between them. A 4-bar metronome on the OLED keeps the beat
 * (1 bar = 2 seconds) so you can count the gaps.
 *
 * Power-up order:
 *   1. REMOTE SETUP: press 1, 2 ... 9, 0 and a LOCK key, once each.
 *      (If a remote is already saved, a button tap on the first screen
 *      keeps it.)
 *   2. CODE SETUP: tap your code with the rhythm you want (3 to 8 keys,
 *      gaps of 1 to 4 bars), then tap the button (or wait), then repeat it
 *      once to confirm. (A button tap before the first key keeps the saved
 *      code.)
 *   3. LOCKED. Right code = UNLOCKED. Wrong code = stays locked, try again
 *      right away. There is NO lockout / cooldown.
 *
 * Latch and LEDs are always set together: locked = servo SERVO_LOCK + red LED,
 * unlocked = servo SERVO_UNLOCK + green LED.
 *
 * Buzzer: drives a 2.7 kHz tone (piezo resonance, the loudest it gets) for
 * events. The metronome tick is a lower 1 kHz double blip, so you can tell
 * the two apart by pitch AND by pattern. BUZZ_TONE 0 = plain on/off for an
 * active buzzer module (then only the pattern differs).
 *
 * Push button (RA4):
 *   unlocked: tap = lock
 *   locked or unlocked: hold 5 s = set up a new remote (code stays the same),
 *             hold 10 s = change the code (enter the old code first)
 *             (beep at 5 s and again at 10 s, then let go)
 *   remote setup: tap = skip this key (first screen: keep saved remote)
 *   code setup: tap = done (before any key: keep the saved code)
 *   held at power-on for 3 s = factory reset
 * Enter the code again while UNLOCKED (2 right in a row) to set a new code.
 *
 * Target : PIC16F1829 on the Viva 5.4 board, 4 MHz internal, XC8 v3.10, Snap
 * Files  : main.c + font8x8.h (don't add the course i2c.h / SSD1306.h)
 * Pins   : RA2 IR receiver OUT, RA4 button to GND, RC5 servo (CCP1),
 *          RC4 buzzer (1k -> 2N3904), RC0 green LED, RC1 red LED,
 *          RB4 OLED SDA, RB6 OLED SCL
 * Timers : TMR0 1 ms tick (clock, metronome, buzzer pattern, IR frame end)
 *          TMR1 1 us free run (IR pulse lengths)
 *          TMR2 servo PWM
 *          TMR4 buzzer tone (only runs while the buzzer is on)
 */

#ifdef SIM
#include "sim_xc.h"         // PC test build (see test/)
#else
#include <xc.h>
#endif
#include <stdint.h>
#include "font8x8.h"        // 8x8 font from the course SSD1306.h

#ifndef SIM
// CONFIG1
#pragma config FOSC = INTOSC    // internal oscillator
#pragma config WDTE = OFF
#pragma config PWRTE = ON
#pragma config MCLRE = ON
#pragma config CP = OFF
#pragma config CPD = OFF
#pragma config BOREN = ON       // brown-out reset on (the screen shows it if it happens)
#pragma config CLKOUTEN = OFF
#pragma config IESO = OFF
#pragma config FCMEN = OFF
// CONFIG2
#pragma config WRT = OFF
#pragma config PLLEN = OFF
#pragma config STVREN = ON
#pragma config BORV = LO
#pragma config LVP = ON         // Snap programs in LVP mode
#endif

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000
#endif

// =====================================================================
// Settings you might want to change
// =====================================================================
#define BEAT_MS         2000    // one metronome bar = 2 s
#define TOL_MS          700     // a gap can be this far off (ms) and still count
#define MAX_GAP_BEATS   4       // longest gap you can put inside a code
#define END_WAIT_MS     1000    // after the last key, wait this long, then check
#define MIN_LEN         3       // shortest code you can set
#define MAX_LEN         8       // longest code (fits one OLED row)
#define SHOW_DIGITS     1       // 1 = show keys on screen (demo), 0 = show *
#define SERVO_LOCK      150     // PWM steps of 16 us: 150 = 2.4 ms (locked, pushed out further)
#define SERVO_UNLOCK    62      //                     62 = 1.0 ms (unlocked)
#define BUZZ_TONE       1       // 1 = tone (piezo / passive buzzer, loudest)
                                // 0 = steady on/off (active buzzer module)
#define METRO_TICK      1       // 1 = metronome ticks out loud while you type
#define I2C_SPEED       9       // SSP1ADD: 9 = 100 kHz like the labs, 4 = 200 kHz
#define I2C_SLOW        0       // 1 = use the course's 1 ms per byte wait instead

// Derived timings
#define ENTRY_TIMEOUT_MS  ((MAX_GAP_BEATS * BEAT_MS) + TOL_MS + 300)  // gave up mid-code
#define SET_END_MS        ((MAX_GAP_BEATS * BEAT_MS) + 1000)          // new code done
#define LEARN_TIMEOUT_MS  30000UL
#define MSG_MS            2500
#define PRESS_GAP_MS      250   // frames closer than this = the same key press
#define LEARN_WAIT_MS     1000  // remote setup: ignore the remote this long after each key
#define HOLD_REMOTE_MS    5000  // hold the button this long = set up a new remote
#define HOLD_CODE_MS      10000 // hold this long = change the code (old code first)
#define HOLD_MS           300   // same code again within this = key is held down
#define IR_END_MS         10    // this long with no IR edges = frame finished
#define IR_MIN_EDGES      12    // shorter frames are noise
#define IR_MAX            100   // pulse lengths stored per frame

// =====================================================================
// Pins
// =====================================================================
#define BUZZER      LATCbits.LATC4
#define LED_GREEN   LATCbits.LATC0
#define LED_RED     LATCbits.LATC1
#define BUTTON      PORTAbits.RA4       // 0 = pressed
#define IR_PIN      PORTAbits.RA2       // 0 = IR light seen

// =====================================================================
// Keys
// =====================================================================
#define K_LOCK      10                  // 0-9 are the digit keys
#define NKEYS       11
#define K_NONE      0xFF                // a key we don't know

#define CODE_NONE   0UL                 // ir_decode(): junk / noise
#define CODE_REPEAT 1UL                 // ir_decode(): NEC "still holding" frame

const uint8_t LEARN_ORDER[NKEYS] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, K_LOCK };

// Default code 1 . . 2 . 3 . . . 4   (gap[0] is unused)
#define DEF_LEN 4
const uint8_t DEF_KEY[DEF_LEN] = { 1, 2, 3, 4 };
const uint8_t DEF_GAP[DEF_LEN] = { 0, 2, 1, 3 };

// =====================================================================
// EEPROM map (256 bytes)
// =====================================================================
#define EE_MAGIC    0       // 0x5A
#define EE_VER      1       // layout version
#define EE_LEN      3
#define EE_KEY      4       // 8 bytes
#define EE_GAP      12      // 8 bytes
#define EE_TABLE    32      // 11 keys x 2 slots x 4 bytes = 88 bytes
#define MAGIC       0x5A
#define LAYOUT_VER  3       // 3 = no preloaded kit remotes

// =====================================================================
// Buzzer patterns: on, off, on, ... in 10 ms units, 0 = end
// =====================================================================
// Events use the high tone, the metronome tick uses the low tone.
const uint8_t BZ_KEY[]    = { 12, 0 };                  // key press: one beep
const uint8_t BZ_OPEN[]   = { 12, 6, 12, 6, 50, 0 };    // right code
const uint8_t BZ_LOCK[]   = { 30, 0 };
const uint8_t BZ_WRONG[]  = { 100, 0 };                 // 1 s long beep
const uint8_t BZ_SAVED[]  = { 8, 6, 8, 6, 8, 6, 40, 0 };
const uint8_t BZ_CUE[]    = { 10, 0 };
const uint8_t BZ_CUE2[]   = { 10, 8, 10, 0 };
const uint8_t BZ_ERR[]    = { 25, 10, 25, 0 };
const uint8_t BZ_TICK[]   = { 3, 4, 3, 0 };             // metronome: low "tk-tk"

// TMR4 settings for the tone (Fosc/4 = 1 MHz). The pin flips every PR4+1
// counts, so the tone is 1 MHz / (2 x prescale x (PR4+1)).
#define TONE_HI_PR   184        // 1:1 -> 2.70 kHz (piezo resonance, loud)
#define TONE_HI_CON  0x00
#define TONE_LO_PR   124        // 1:4 -> 1.00 kHz (metronome)
#define TONE_LO_CON  0x01

// =====================================================================
// Shared with the ISR
// =====================================================================
volatile uint32_t ms_ticks = 0;         // 1 ms clock
volatile uint16_t metro_ms = 0;         // ms into the current beat
volatile uint8_t  metro_beat = 0;       // 0-3
volatile uint16_t bz_cnt = 0;           // ms left in this buzzer step
volatile uint8_t  bz_on = 0;            // buzzer sounding right now
const uint8_t * volatile bz_ptr = 0;    // current buzzer pattern step

volatile uint16_t ir_buf[IR_MAX];       // mark, space, mark ... lengths in us
volatile uint8_t  ir_n = 0;             // lengths stored in the frame being received
volatile uint8_t  ir_len = 0;           // lengths in the finished frame
volatile uint8_t  ir_idle = 0;          // ms since the last IR edge
volatile uint8_t  ir_active = 0;        // in the middle of a frame
volatile uint8_t  ir_skip = 0;          // frame started while ir_buf was busy
volatile uint8_t  ir_ready = 0;         // finished frame waiting for main
volatile uint32_t ir_t_start = 0;       // ms when this frame started
volatile uint32_t ir_t_frame = 0;       // ms when the finished frame started

// =====================================================================
// Main-loop state
// =====================================================================
enum { ST_LOCKED, ST_UNLOCKED, ST_SET, ST_CONFIRM, ST_LEARN, ST_VERIFY };
static uint8_t state;
static uint8_t ret_st;                  // setup screens go back here (latch stays as it was)
static uint8_t boot_flow;               // 1 = power-up: remote setup, then code setup

static uint32_t keytab[NKEYS][2];       // learned remote codes

static uint8_t pw_len;                  // the saved code
static uint8_t pw_key[MAX_LEN];
static uint8_t pw_gap[MAX_LEN];         // beats before each key
static uint8_t nw_len;                  // new code waiting to be confirmed
static uint8_t nw_key[MAX_LEN];
static uint8_t nw_gap[MAX_LEN];

static uint8_t  en_n;                   // keys pressed in this entry
static uint8_t  en_key[MAX_LEN + 1];
static uint16_t en_gap[MAX_LEN + 1];    // ms since the key before
static uint32_t en_last;                // ms of the last key

static uint8_t  learn_i, learn_saved;
static uint8_t  ir_std;                 // last frame was a checked NEC/Samsung frame
static uint32_t learn_last;
static uint32_t learn_key_t;            // when the last key was learned
static const char *rst_why;             // why the PIC last started (shown at power-up)

static uint32_t last_code, last_frame_t;

static uint32_t state_t;                // when we entered this state
static uint8_t  msg_on;
static uint32_t msg_until;

static uint8_t  metro_on, metro_shown, tick_beat, metro_empty;

static uint8_t  btn_raw, btn_down, btn_stage;
static uint32_t btn_t_raw, btn_t_down;

static char line[17];

// Buzzer output follows bz_on: tone mode starts / stops TMR4, which flips RC4
#if BUZZ_TONE
#define BZ_APPLY() do { if (bz_on) T4CONbits.TMR4ON = 1; \
                        else { T4CONbits.TMR4ON = 0; BUZZER = 0; } } while (0)
#else
#define BZ_APPLY() do { BUZZER = bz_on; } while (0)
#endif

// =====================================================================
// Interrupts
// =====================================================================
void __interrupt() ISR(void) {
    uint16_t t;

    // ---- TMR4: buzzer tone, flip RC4 ----
    if (PIR3bits.TMR4IF) {
        PIR3bits.TMR4IF = 0;
        LATC ^= 0x10;
    }

    // ---- TMR0: 1 ms tick ----
    if (INTCONbits.TMR0IE && INTCONbits.TMR0IF) {
        INTCONbits.TMR0IF = 0;
        TMR0 += 6;                      // 250 counts of 4 us = 1 ms
        ms_ticks++;

        if (++metro_ms >= BEAT_MS) {    // metronome
            metro_ms = 0;
            metro_beat = (metro_beat + 1) & 3;
        }

        if (bz_ptr) {                   // buzzer pattern player
            if (--bz_cnt == 0) {
                bz_ptr++;
                if (*bz_ptr == 0) {
                    bz_on = 0;
                    bz_ptr = 0;
                } else {
                    bz_on = !bz_on;
                    t = *bz_ptr;
                    bz_cnt = (t << 3) + (t << 1);   // x10, no multiply in the ISR
                }
                BZ_APPLY();
            }
        }

        // IR frame is over once the line has been quiet (high) for 10 ms
        if (ir_active) {
            if (ir_idle < 255) ir_idle++;
            if ((ir_idle >= IR_END_MS && IR_PIN) || ir_idle >= 120) {
                ir_active = 0;
                OPTION_REG &= ~0x40;    // next frame starts with a falling edge
                INTCONbits.INTF = 0;
                if (!ir_skip && !ir_ready && ir_n >= 3) {
                    ir_len = ir_n;
                    ir_t_frame = ir_t_start;
                    ir_ready = 1;
                }
            }
        }
    }

    // ---- RA2 edge from the IR receiver (both edges, INTEDG flips) ----
    if (INTCONbits.INTE && INTCONbits.INTF) {
        INTCONbits.INTF = 0;
        T1CONbits.TMR1ON = 0;
        t = ((uint16_t)TMR1H << 8) | TMR1L;
        TMR1H = 0;
        TMR1L = 0;
        T1CONbits.TMR1ON = 1;
        OPTION_REG ^= 0x40;             // catch the opposite edge next
        ir_idle = 0;

        if (!ir_active) {               // first edge of a new frame
            ir_active = 1;
            ir_n = 0;
            ir_skip = ir_ready;         // main hasn't read the last one yet
            ir_t_start = ms_ticks;
        } else if (!ir_skip && ir_n < IR_MAX) {
            ir_buf[ir_n++] = t;
        }
    }
}

// =====================================================================
// Small helpers
// =====================================================================
#ifdef SIM
void Sim_Slow(void);                // PC test: code takes time, like on the PIC
#endif

uint32_t Millis(void) {
    uint32_t m;
#ifdef SIM
    Sim_Slow();
#endif
    INTCONbits.GIE = 0;
    m = ms_ticks;
    INTCONbits.GIE = 1;
    return m;
}

#ifdef SIM
void Sim_Wait(void);                // PC test: lets fake time pass
#define WAIT_TICK() Sim_Wait()
#else
#define WAIT_TICK()
#endif

static void Beep_At(const uint8_t *pat, uint8_t pr, uint8_t con) {
    INTCONbits.GIE = 0;
    T4CON = con;                        // also stops TMR4 for a moment
    PR4 = pr;
    TMR4 = 0;
    bz_ptr = pat;
    bz_cnt = (uint16_t)pat[0] * 10;
    bz_on = 1;
    BZ_APPLY();
    INTCONbits.GIE = 1;
}

static void Beep(const uint8_t *pat) { Beep_At(pat, TONE_HI_PR, TONE_HI_CON); }

static void Servo_Set(uint8_t val) {
    CCPR1L = val >> 2;
    CCP1CON = (uint8_t)((CCP1CON & 0xCF) | ((val & 0x03) << 4));   // DC1B = low 2 bits
}

// Restart the metronome from a key pressed at time t (ms): all 4 bars go
// empty, bar 1 fills 1 bar (2 s) later, bar 2 after 2 bars and so on. So
// "press the next key when bar N fills" = a gap of N bars.
static void Metro_Sync(uint32_t t) {
    uint32_t el;
    INTCONbits.GIE = 0;
    el = ms_ticks - t;
    metro_ms = (el < BEAT_MS) ? (uint16_t)el : 0;
    metro_beat = 3;                     // next beat -> 0 = bar 1
    INTCONbits.GIE = 1;
    metro_empty = 1;
    metro_shown = 0xFF;                 // force a full redraw
    tick_beat = 3;                      // no tick on top of the key beep
}

static void str_copy(char *d, const char *s) {
    while ((*d++ = *s++) != 0);
}

// =====================================================================
// I2C (MSSP1, master). Same idea as the course i2c.h but it waits for the
// hardware to finish instead of 1 ms per byte, so the screen is ~10x faster.
// Every wait has a time limit, so a loose OLED wire can't freeze the lock.
// =====================================================================
#ifndef SIM
static void i2c_Idle(void) {
#if I2C_SLOW
    __delay_ms(1);
#else
    uint16_t n = 1500;
    while (((SSP1CON2 & 0x1F) || (SSP1STAT & 0x04)) && --n);
#endif
}

void i2c_Init(void) {
    TRISBbits.TRISB4 = 1;               // SDA
    TRISBbits.TRISB6 = 1;               // SCL
    SSP1CON1 = 0b00101000;              // I2C master
    SSP1CON2 = 0x00;
    SSP1ADD = I2C_SPEED;
    SSP1STAT = 0b11000000;
}

void i2c_Start(void) { i2c_Idle(); SSP1CON2bits.SEN = 1; }
void i2c_Stop(void)  { i2c_Idle(); SSP1CON2bits.PEN = 1; }
void i2c_Write(unsigned char d) { i2c_Idle(); SSP1BUF = d; }
#endif

// =====================================================================
// OLED drawing (128 x 64, 8 pages of 8 rows)
//   page 0-1  big status (LOCKED / UNLOCKED ...)
//   page 2    hint / messages
//   page 3    keys pressed
//   page 4    beats between keys
//   page 5-7  4-bar metronome
// =====================================================================
static void Oled_At(uint8_t page, uint8_t x) {
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x00);                    // commands follow
    i2c_Write(0xB0 | page);
    i2c_Write(0x10 | (x >> 4));
    i2c_Write(x & 0x0F);
    i2c_Stop();
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x40);                    // data follows
}

// Whole 16-character row in the 8x8 font, padded with spaces
static void Text(uint8_t page, const char *s) {
    uint8_t i, col;
    char c;
    Oled_At(page, 0);
    for (col = 0; col < 16; col++) {
        c = *s;
        if (c) s++; else c = ' ';
        if (c < ' ' || c > '~') c = '?';
        for (i = 0; i < 8; i++) i2c_Write(FONT8[c - 32][i]);
    }
    i2c_Stop();
}

// One character at column col (0-15)
static void Put(uint8_t page, uint8_t col, char c) {
    uint8_t i;
    Oled_At(page, (uint8_t)(col << 3));
    for (i = 0; i < 8; i++) i2c_Write(FONT8[c - 32][i]);
    i2c_Stop();
}

// Double-size text (8x8 font stretched to 16x16) on pages 0-1, centered,
// max 8 characters
static uint8_t Stretch(uint8_t b) {     // 4 bits -> 8 bits, each bit doubled
    uint8_t r = 0, i;
    for (i = 0; i < 4; i++) if (b & (1 << i)) r |= (uint8_t)(3 << (2 * i));
    return r;
}

static void Big(const char *s) {
    uint8_t len = 0, half, i, col, lead, v;
    char c;
    while (s[len] && len < 8) len++;
    lead = (8 - len) * 8;               // left margin in pixels
    for (half = 0; half < 2; half++) {
        Oled_At(half, 0);
        for (i = 0; i < lead; i++) i2c_Write(0);
        for (col = 0; col < len; col++) {
            c = s[col];
            for (i = 0; i < 8; i++) {
                v = FONT8[c - 32][i];
                v = Stretch(half ? (v >> 4) : (v & 0x0F));
                i2c_Write(v);
                i2c_Write(v);
            }
        }
        for (i = lead + len * 16; i < 128; i++) i2c_Write(0);
        i2c_Stop();
    }
}

// SSD1306 start-up (same settings as the course SSD1306_Init) + clear
const uint8_t OLED_INIT[] = {
    0xAE, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xFF,
    0xA4, 0xA6, 0xD5, 0x80, 0xD9, 0x25, 0xDB, 0x20, 0x22, 0x00, 0x07,
    0x20, 0x02, 0x8D, 0x14, 0xAF
};

static void Clear_Page(uint8_t page);

static void Oled_Init(void) {
    uint8_t i;
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x00);
    for (i = 0; i < sizeof(OLED_INIT); i++) i2c_Write(OLED_INIT[i]);
    i2c_Stop();
    for (i = 0; i < 8; i++) Clear_Page(i);
}

static void Clear_Page(uint8_t page) {
    uint8_t x;
    Oled_At(page, 0);
    for (x = 0; x < 128; x++) i2c_Write(0);
    i2c_Stop();
}

// ---- metronome bars: 4 bars, 26 px wide, 9/14/19/24 px tall ----
#define BAR_X0   1
#define BAR_STEP 33
#define BAR_W    26

static uint8_t Rows_From(uint8_t base, uint8_t top) {
    if (top <= base) return 0xFF;
    if (top >= base + 8) return 0x00;
    return (uint8_t)(0xFF << (top - base));
}

static void Draw_Bar(uint8_t b, uint8_t filled) {
    uint8_t p, x, top, edge, mid, base;
    top = 24 - (9 + b * 5);             // first row of the bar inside the 24-row area
    for (p = 0; p < 3; p++) {
        base = p * 8;
        edge = Rows_From(base, top);
        if (filled) {
            mid = edge;
        } else {                        // outline only: top and bottom rows
            mid = 0;
            if (top >= base && top < base + 8) mid |= (uint8_t)(1 << (top - base));
            if (p == 2) mid |= 0x80;
        }
        Oled_At(5 + p, BAR_X0 + b * BAR_STEP);
        for (x = 0; x < BAR_W; x++)
            i2c_Write((x == 0 || x == BAR_W - 1) ? edge : mid);
        i2c_Stop();
    }
}

// Bars fill up 1, 1-2, 1-2-3, 1-2-3-4, then start over
static void Metro_Update(void) {
    uint8_t b, i;
    if (!metro_on) {
        if (metro_shown != 0xFE) {
            Clear_Page(5); Clear_Page(6); Clear_Page(7);
            metro_shown = 0xFE;
        }
        return;
    }
    b = metro_beat;
    if (metro_empty) {                  // just after a key: all bars empty
        if (b == 3) {
            if (metro_shown != 0xFD) {
                for (i = 0; i < 4; i++) Draw_Bar(i, 0);
                metro_shown = 0xFD;
            }
            return;
        }
        metro_empty = 0;                // first bar since the key
    }
    if (b == metro_shown) return;
    if (b == 0 || metro_shown > 3 || b < metro_shown) {
        for (i = 0; i < 4; i++) Draw_Bar(i, i <= b);
    } else {
        for (i = metro_shown + 1; i <= b; i++) Draw_Bar(i, 1);
    }
    metro_shown = b;
}

// =====================================================================
// EEPROM
// =====================================================================
#ifndef SIM
static uint8_t EE_Read(uint8_t a) {
    EEADRL = a;
    EECON1bits.CFGS = 0;
    EECON1bits.EEPGD = 0;
    EECON1bits.RD = 1;
    return EEDATL;
}

static void EE_Write(uint8_t a, uint8_t v) {
    if (EE_Read(a) == v) return;        // save wear (and time)
    EEADRL = a;
    EEDATL = v;
    EECON1bits.CFGS = 0;
    EECON1bits.EEPGD = 0;
    EECON1bits.WREN = 1;
    INTCONbits.GIE = 0;
    EECON2 = 0x55;
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    INTCONbits.GIE = 1;
    while (EECON1bits.WR);              // about 4 ms
    EECON1bits.WREN = 0;
}
#endif

static void Save_Code(void) {
    uint8_t i;
    EE_Write(EE_LEN, pw_len);
    for (i = 0; i < MAX_LEN; i++) {
        EE_Write(EE_KEY + i, i < pw_len ? pw_key[i] : 0);
        EE_Write(EE_GAP + i, i < pw_len ? pw_gap[i] : 0);
    }
}

static void Save_Keys(void) {
    uint8_t k, s, b, a = EE_TABLE;
    uint32_t v;
    for (k = 0; k < NKEYS; k++)
        for (s = 0; s < 2; s++) {
            v = keytab[k][s];
            for (b = 0; b < 4; b++) { EE_Write(a++, (uint8_t)v); v >>= 8; }
        }
}

static void Load_Keys(void) {
    uint8_t k, s, b, a = EE_TABLE;
    uint32_t v;
    for (k = 0; k < NKEYS; k++)
        for (s = 0; s < 2; s++) {
            v = 0;
            for (b = 0; b < 4; b++) v |= (uint32_t)EE_Read(a++) << (8 * b);
            keytab[k][s] = v;
        }
}

static void Factory_Reset(void) {
    uint8_t k, i;
    for (k = 0; k < NKEYS; k++) { keytab[k][0] = 0; keytab[k][1] = 0; }
    pw_len = DEF_LEN;
    for (i = 0; i < DEF_LEN; i++) { pw_key[i] = DEF_KEY[i]; pw_gap[i] = DEF_GAP[i]; }
    Save_Keys();
    Save_Code();
    EE_Write(EE_VER, LAYOUT_VER);
    EE_Write(EE_MAGIC, MAGIC);
}

static void Load_All(void) {
    uint8_t i;
    if (EE_Read(EE_MAGIC) != MAGIC || EE_Read(EE_VER) != LAYOUT_VER) {
        Factory_Reset();                // first power-up
        return;
    }
    Load_Keys();
    pw_len = EE_Read(EE_LEN);
    if (pw_len < MIN_LEN || pw_len > MAX_LEN) { Factory_Reset(); return; }
    for (i = 0; i < pw_len; i++) {
        pw_key[i] = EE_Read(EE_KEY + i);
        pw_gap[i] = EE_Read(EE_GAP + i);
    }
}

// =====================================================================
// IR decoding. ir_buf holds mark, space, mark, space ... mark (in us).
// 1. NEC "key held" frame -> CODE_REPEAT
// 2. Long leader (NEC / LG 9 ms + 4.5 ms, Samsung 4.5 ms + 4.5 ms): exactly
//    32 bits, 560 us marks, 560 / 1690 us spaces, fixed limits so one odd
//    pulse can't move the threshold. Byte 3 must be the inverse of byte 4
//    (true for NEC, LG and Samsung), otherwise the frame was garbled and is
//    dropped. Samsung has no repeat frame, it resends the whole code while
//    you hold the key; IR_Poll treats that as one press.
// 3. If marks are all the same and spaces come in short/long, the bits are in
//    the spaces (NEC, Samsung, LG, JVC, Panasonic ...). If spaces are all the
//    same and marks are short/long, the bits are in the marks (Sony).
//    For a 32-bit NEC frame this gives the same raw code as the benchmark.
// 3. Anything else (RC5, RC6 ...): hash of the pulse pattern. Same key,
//    same hash.
// =====================================================================
static uint32_t IR_Decode(void) {
    uint8_t n = ir_len, i, start, first, nbits;
    uint16_t d, mnM = 0xFFFF, mxM = 0, mnS = 0xFFFF, mxS = 0, thr, extra = 0;
    uint32_t code = 0, a, b;

    ir_std = 0;
    if (n <= 4) {
        if (ir_buf[0] > 7000 && ir_buf[1] > 1700 && ir_buf[1] < 3000) return CODE_REPEAT;
        return CODE_NONE;
    }
    if (n < IR_MIN_EDGES) return CODE_NONE;

    if (ir_buf[0] > 3000 && ir_buf[1] > 3000 && ir_buf[1] < 6000) {
        if (n < 67) return CODE_NONE;   // cut short
        for (i = 2; i < 66; i += 2) {
            if (ir_buf[i] < 250 || ir_buf[i] > 1100) return CODE_NONE;
            d = ir_buf[i + 1];
            if (d < 250 || d > 2500) return CODE_NONE;
            code >>= 1;
            if (d > 1120) code |= 0x80000000UL;
        }
        if ((uint8_t)(code >> 16) != (uint8_t)~(uint8_t)(code >> 24)) return CODE_NONE;
        ir_std = 1;
        return code;
    }

    // a first mark at least twice the shortest later mark is a header
    for (i = 2; i < n; i += 2) if (ir_buf[i] < mnM) mnM = ir_buf[i];
    start = ((uint32_t)ir_buf[0] >= 2UL * mnM) ? 2 : 0;

    mnM = 0xFFFF;
    for (i = start; i < n; i++) {
        d = ir_buf[i];
        if ((i - start) & 1) { if (d < mnS) mnS = d; if (d > mxS) mxS = d; }
        else                 { if (d < mnM) mnM = d; if (d > mxM) mxM = d; }
    }

    if (mxS > mnS + (mnS >> 1) && mxM < mnM + (mnM >> 1)) {
        thr = (mnS >> 1) + (mxS >> 1);  // bits in the spaces
        first = start + 1;
    } else if (mxM > mnM + (mnM >> 1) && mxS < mnS + (mnS >> 1)) {
        thr = (mnM >> 1) + (mxM >> 1);  // bits in the marks
        first = start;
    } else {
        code = 2166136261UL;            // FNV-1a over "shorter/same/longer"
        for (i = start; i + 2 < n; i++) {
            a = ir_buf[i];
            b = ir_buf[i + 2];
            code ^= (b * 5 < a * 4) ? 0 : (a * 5 < b * 4) ? 2 : 1;
            code *= 16777619UL;
        }
        if (code < 2) code += 2;
        return code;
    }

    nbits = 0;
    for (i = first; i < n; i += 2) {
        d = ir_buf[i] > thr;
        if (nbits < 32) {
            code >>= 1;
            if (d) code |= 0x80000000UL;
        } else {
            extra = (uint16_t)((extra << 1) | (extra >> 15)) ^ d;
        }
        nbits++;
    }
    if (nbits != 32) code ^= ((uint32_t)nbits << 24) ^ extra ^ 0x00A50000UL;
    if (code < 2) code += 2;
    return code;
}

static uint8_t Key_Of(uint32_t c) {
    uint8_t k;
    for (k = 0; k < NKEYS; k++)
        if (keytab[k][0] == c || keytab[k][1] == c) return k;
    return K_NONE;
}

static uint8_t Have_Remote(void) {   // any digit key learned?
    uint8_t k;
    for (k = 0; k < 10; k++) if (keytab[k][0]) return 1;
    return 0;
}

static char Key_Name(uint8_t k) {
    if (k == K_NONE) return '?';
    if (k == K_LOCK) return 'L';
    return '0' + k;
}

static char Key_Char(uint8_t k) {     // what the entry row shows
    if (!SHOW_DIGITS && k != K_NONE) return '*';
    return Key_Name(k);
}

// =====================================================================
// Screens
// =====================================================================
static void Hint(void) {
    switch (state) {
    case ST_LOCKED:   Text(2, "Tap code on beat"); break;
    case ST_UNLOCKED: Text(2, "Button = lock"); break;
    case ST_VERIFY:   Text(2, "Old code first"); break;
    case ST_SET:      Text(2, en_n ? "Btn/wait = done" : "Tap new code"); break;
    case ST_CONFIRM:  Text(2, "Same code again"); break;
    case ST_LEARN:
        if (LEARN_ORDER[learn_i] == K_LOCK) {
            Text(2, "Press LOCK key");
        } else {
            str_copy(line, "Press X");
            line[6] = Key_Name(LEARN_ORDER[learn_i]);
            Text(2, line);
        }
        break;
    }
}

static void Idle_Rows(void) {
    switch (state) {
    case ST_LOCKED:
    case ST_UNLOCKED:
        Text(3, "Hold 5s =remote");
        Text(4, "Hold 10s=code");
        break;
    case ST_VERIFY:
        Text(3, "Btn = cancel");
        Text(4, "");
        break;
    case ST_SET:
        Text(3, "1-4 bars a gap");
        Text(4, "Btn first=keep");
        break;
    case ST_LEARN:
        Text(3, (learn_saved && learn_i == 0) ?
                "Btn = keep saved" : "Btn = skip key");
        Text(4, "");
        break;
    default:
        Text(3, "");
        Text(4, "");
        break;
    }
}

static void Screen(void) {
    switch (state) {
    case ST_LOCKED:   Big("LOCKED"); break;
    case ST_UNLOCKED: Big("UNLOCKED"); break;
    case ST_VERIFY:   Big("OLD CODE"); break;
    case ST_SET:      Big("NEW CODE"); break;
    case ST_CONFIRM:  Big("CONFIRM"); break;
    case ST_LEARN:    Big("REMOTE"); break;
    }
    metro_on = (state != ST_LEARN);
    metro_shown = 0xFF;
    msg_on = 0;
    Hint();
    Idle_Rows();
    Metro_Update();
}

static void Msg(const char *s) {
    Text(2, s);
    msg_on = 1;
    msg_until = Millis() + MSG_MS;
}

// The ONLY place the latch moves, and the LEDs always move with it:
// locked = red on, green off; unlocked = green on, red off.
static void Latch(uint8_t open) {
    Servo_Set(open ? SERVO_UNLOCK : SERVO_LOCK);
    LED_GREEN = open ? 1 : 0;
    LED_RED   = open ? 0 : 1;
}

static void Go(uint8_t st) {
    state = st;
    state_t = Millis();
    en_n = 0;
    // setup screens keep the latch the way it was (locked at power-up)
    Latch(st == ST_UNLOCKED || (st != ST_LOCKED && ret_st == ST_UNLOCKED));
    Screen();
}

static void Start_Set(void) {
    nw_len = 0;
    Go(ST_SET);
}

// Leaving code setup (saved, kept or cancelled)
static void Set_Done(const char *m) {
    boot_flow = 0;
    Go(ret_st);
    Msg(m);
}

// =====================================================================
// Code entry
// =====================================================================
static void Draw_Press(uint8_t i) {
    uint16_t g;
    uint8_t rb;
    char c;
    if (i >= MAX_LEN) return;
    Put(3, i * 2, Key_Char(en_key[i]));
    if (i == 0) return;
    g = en_gap[i];
    rb = (uint8_t)((g + BEAT_MS / 2) / BEAT_MS);    // nearest beat
    if (state == ST_SET) {
        if (rb < 1) rb = 1;
        if (rb > MAX_GAP_BEATS) rb = MAX_GAP_BEATS;
        c = '0' + rb;
    } else {
        int16_t off;
        if (rb > 9) {
            c = '+';
        } else {
            off = (int16_t)g - (int16_t)((uint16_t)rb * BEAT_MS);
            if (off < 0) off = -off;
            c = (off > TOL_MS || rb == 0) ? '~' : '0' + rb;
        }
    }
    Put(4, i * 2 - 1, c);               // between the two keys
}

static void Entry_Add(uint8_t k, uint32_t t) {
    uint32_t g;
    Metro_Sync(t);                      // metronome restarts on every key
    if (en_n == 0) {
        Text(3, "");
        Text(4, "");
    }
    if (en_n <= MAX_LEN) {
        g = en_n ? t - en_last : 0;
        en_key[en_n] = k;
        en_gap[en_n] = g > 60000UL ? 60000U : (uint16_t)g;
        en_n++;
        Draw_Press(en_n - 1);
    } else {
        en_n = MAX_LEN + 1;             // way too many, will fail
    }
    en_last = t;
}

static uint8_t Entry_Matches(uint8_t len, const uint8_t *key, const uint8_t *gap) {
    uint8_t i;
    int16_t off;
    if (en_n != len) return 0;
    for (i = 0; i < len; i++) if (en_key[i] != key[i]) return 0;
    for (i = 1; i < len; i++) {
        off = (int16_t)en_gap[i] - (int16_t)((uint16_t)gap[i] * BEAT_MS);
        if (off < 0) off = -off;
        if (off > TOL_MS) return 0;
    }
    return 1;
}

static void Right_Code(void) {
    Beep(BZ_OPEN);
    if (state == ST_LOCKED) {
        Go(ST_UNLOCKED);
        Msg("Code OK, open!");
    } else {                            // old code checked (or 2nd right
        if (state != ST_VERIFY) ret_st = ST_UNLOCKED;   // code while open)
        Start_Set();                    // -> set a new code
    }
}

// Wrong code: long beep, stays as it is, try again right away (no lockout)
static void Wrong_Code(void) {
    Beep(BZ_WRONG);
    en_n = 0;
    Msg("Wrong, try again");
}

static void Finish_Set(void) {
    uint8_t i, rb;
    if (en_n < MIN_LEN || en_n > MAX_LEN) {
        Beep(BZ_ERR);
        Msg(en_n > MAX_LEN ? "Too long (max 8)" : "Too short: 3+");
        en_n = 0;
        return;
    }
    nw_len = en_n;
    for (i = 0; i < nw_len; i++) {
        nw_key[i] = en_key[i];
        rb = (uint8_t)((en_gap[i] + BEAT_MS / 2) / BEAT_MS);
        if (rb < 1) rb = 1;
        if (rb > MAX_GAP_BEATS) rb = MAX_GAP_BEATS;
        nw_gap[i] = i ? rb : 0;
    }
    Beep(BZ_CUE2);
    Go(ST_CONFIRM);
}

// Called every loop: has the entry finished or timed out?
static void Entry_Poll(uint32_t now) {
    uint32_t el;
    uint8_t len;
    if (!en_n) return;
    el = now - en_last;
    if (state == ST_SET) {
        if (el >= SET_END_MS) Finish_Set();
        return;
    }
    len = (state == ST_CONFIRM) ? nw_len : pw_len;
    if (en_n >= len) {
        if (el < END_WAIT_MS) return;   // the "wait 1 second" at the end
        if (state == ST_CONFIRM) {
            if (Entry_Matches(nw_len, nw_key, nw_gap)) {
                uint8_t i;
                pw_len = nw_len;
                for (i = 0; i < pw_len; i++) { pw_key[i] = nw_key[i]; pw_gap[i] = nw_gap[i]; }
                Save_Code();
                Beep(BZ_SAVED);
                Set_Done("New code saved!");
            } else {
                Beep(BZ_WRONG);         // set it again from the start
                Start_Set();
                Msg("No match, again");
            }
        } else if (Entry_Matches(pw_len, pw_key, pw_gap)) {
            Right_Code();
        } else {
            Wrong_Code();
        }
    } else if (el >= ENTRY_TIMEOUT_MS) {
        en_n = 0;
        Beep(BZ_ERR);
        if (state == ST_CONFIRM) { Start_Set(); Msg("Too slow, again"); }
        else Msg("Too slow, again");
    }
}

// =====================================================================
// Learn mode
// =====================================================================
static void Learn_Start(void) {
    uint8_t k;
    learn_saved = Have_Remote();        // keytab still holds the saved remote
    for (k = 0; k < NKEYS; k++) { keytab[k][0] = 0; keytab[k][1] = 0; }
    learn_i = 0;
    learn_last = Millis();
    learn_key_t = learn_last - LEARN_WAIT_MS;
    Go(ST_LEARN);
}

// Remote setup finished (or the saved one was kept)
static void Learn_Done(const char *m) {
    if (boot_flow) { Start_Set(); Msg(m); }  // power-up: code setup next
    else { Go(ret_st); Msg(m); }
}

static void Learn_Next(void) {
    if (++learn_i >= NKEYS) {
        uint8_t i, miss = 0;
        if (!Have_Remote()) { Beep(BZ_ERR); Learn_Start(); return; }
        Save_Keys();
        for (i = 0; i < pw_len; i++)
            if (keytab[pw_key[i]][0] == 0) miss = 1;
        Beep(BZ_SAVED);
        Learn_Done((miss && !boot_flow) ? "Code key skipped" : "Remote saved!");
        return;
    }
    Hint();
    if (learn_i == 1) Text(3, "Btn = skip key");
}

static void Learn_Press(uint32_t c) {
    uint8_t k = LEARN_ORDER[learn_i], j, kk, i, nib;
    learn_last = Millis();
    for (j = 0; j < learn_i; j++) {     // used by a key we already learned?
        kk = LEARN_ORDER[j];
        if (keytab[kk][0] == c || keytab[kk][1] == c) {
            if (j + 1 == learn_i) return;   // late frame of the last key: ignore
            Beep(BZ_ERR);
            str_copy(line, "Used by X");
            line[8] = Key_Name(kk);
            Text(4, line);
            return;
        }
    }
    str_copy(line, "Got ");             // show the code (handy for debugging)
    for (i = 0; i < 8; i++) {
        nib = (uint8_t)(c >> (28 - 4 * i)) & 0x0F;
        line[4 + i] = nib < 10 ? '0' + nib : 'A' + nib - 10;
    }
    line[12] = 0;
    Text(4, line);
    Beep(BZ_KEY);
    keytab[k][0] = c;                   // one press per key
    keytab[k][1] = c;
    learn_key_t = Millis();             // ignore the remote for 1 s now
    Learn_Next();
}

// =====================================================================
// Remote and button
// =====================================================================
static void On_Key(uint32_t c, uint32_t t) {
    uint8_t k;
    if (state == ST_LEARN) { Learn_Press(c); return; }
    k = Key_Of(c);
    if (state == ST_UNLOCKED && k == K_LOCK && en_n == 0) {
        Beep(BZ_LOCK);
        Go(ST_LOCKED);
        return;
    }
    if (state == ST_SET && (k == K_NONE || k == K_LOCK)) {
        Beep(BZ_ERR);
        Msg("Use 0-9 keys");
        return;
    }
    Beep(BZ_KEY);
    Entry_Add(k, t);
    if (state == ST_SET && en_n == 1 && !msg_on) Hint();
}

static void IR_Poll(void) {
    uint32_t c, t, dt;
    if (!ir_ready) return;
    c = IR_Decode();
    t = ir_t_frame;
    ir_ready = 0;                       // ISR may fill ir_buf again
    dt = t - last_frame_t;
    last_frame_t = t;                   // any frame (even a garbled one) = key still down
    if (c == CODE_NONE || c == CODE_REPEAT) return;
    // Only the FIRST frame of a press counts. A frame that starts less than
    // PRESS_GAP_MS after another frame is the same press (held key, resent or
    // extra frames), so it can't spoil remote setup or add a stray key.
    if (dt < PRESS_GAP_MS) return;
    // Remote setup: after a key is learned, nothing counts for 1 s, so the
    // rest of that press (or letting go of it) can't do anything.
    if (state == ST_LEARN && t - learn_key_t < LEARN_WAIT_MS) return;
    if (c == last_code && dt < HOLD_MS) return;     // same key still held
    last_code = c;
    On_Key(c, t);
}

static void Button_Tap(void) {
    switch (state) {
    case ST_LOCKED:
        Msg("Use the remote");
        break;
    case ST_UNLOCKED:
        Beep(BZ_LOCK);
        Go(ST_LOCKED);
        break;
    case ST_SET:
        if (en_n >= MIN_LEN) Finish_Set();
        else if (en_n == 0) { Beep(BZ_CUE); Set_Done("Kept saved code"); }
        else { Beep(BZ_ERR); Msg("Too short: 3+"); en_n = 0; Text(3, ""); Text(4, ""); }
        break;
    case ST_CONFIRM:
        Beep(BZ_ERR);                   // start the new code over
        Start_Set();
        break;
    case ST_VERIFY:
        Beep(BZ_ERR);
        Set_Done("Cancelled");
        break;
    case ST_LEARN:
        Beep(BZ_CUE);
        if (learn_saved && learn_i == 0) {
            Load_Keys();                // keep the saved remote
            Learn_Done("Kept saved remote");
        } else {
            Learn_Next();               // skip this key
        }
        break;
    }
}

static void Button_Poll(uint32_t now) {
    uint8_t raw = !BUTTON;
    if (raw != btn_raw) { btn_raw = raw; btn_t_raw = now; return; }
    if (raw != btn_down && now - btn_t_raw >= 30) {     // 30 ms debounce
        btn_down = raw;
        if (raw) {
            btn_t_down = now;
            btn_stage = 0;
        } else {
            if (btn_stage == 0) Button_Tap();
            else if (state <= ST_UNLOCKED) {    // locked or unlocked
                ret_st = state;                 // latch stays as it is
                boot_flow = 0;
                if (btn_stage == 1) Learn_Start();  // 5 s: new remote, same code
                else Go(ST_VERIFY);                 // 10 s: old code, then new code
            }
            btn_stage = 0;
        }
        return;
    }
    if (btn_down && state <= ST_UNLOCKED) {             // hold cues
        if (btn_stage == 0 && now - btn_t_down >= HOLD_REMOTE_MS) {
            btn_stage = 1; Beep(BZ_CUE); Msg("Let go: remote");
        } else if (btn_stage == 1 && now - btn_t_down >= HOLD_CODE_MS) {
            btn_stage = 2; Beep(BZ_CUE2); Msg("Let go: new code");
        }
    }
}

// =====================================================================
// Setup
// =====================================================================
static void Pin_Clock_Config(void) {
    OSCCON = 0x68;              // 4 MHz internal
    ANSELA = 0x00;              // all digital
    ANSELB = 0x00;
    ANSELC = 0x00;
    LATA = 0x20;                // RA5 high = Viva RGB green LED off
    LATB = 0x00;
    LATC = 0x00;
    TRISA = 0b00011111;         // RA0-RA4 in (ICSP, IR, button), RA5 out
    TRISB = 0b11110000;         // RB4/RB6 in for I2C
    TRISC = 0b11101100;         // RC0, RC1, RC4 out (RC5 set by Servo_Init)
}

static void Servo_Init(void) {
    TRISCbits.TRISC5 = 1;
    PR2 = 255;                  // 256 x 64 us = 16.4 ms (~61 Hz)
    CCP1CON = 0x0C;             // PWM on P1A (RC5)
    CCPTMRS = 0x00;
    Servo_Set(SERVO_LOCK);
    PIR1bits.TMR2IF = 0;
    T2CON = 0b00000111;         // TMR2 on, 1:64
    while (!PIR1bits.TMR2IF) WAIT_TICK();
    TRISCbits.TRISC5 = 0;
    LED_RED = 1;                // locked from the first moment
}

static void Timers_Init(void) {
    OPTION_REG = 0b00000001;    // pull-ups on, INT falling edge, TMR0 1:4
    WPUA = 0x10;                // pull-up on RA4 only
    TMR0 = 6;
    INTCONbits.TMR0IF = 0;
    INTCONbits.TMR0IE = 1;
    T1CON = 0x01;               // TMR1 Fosc/4 1:1 = 1 us
    T1GCON = 0x00;
    TMR1H = 0; TMR1L = 0;
    INTCONbits.INTF = 0;
    INTCONbits.INTE = 1;
    T4CON = TONE_HI_CON;        // buzzer tone timer, off until a beep
    PR4 = TONE_HI_PR;
    PIR3bits.TMR4IF = 0;
    PIE3bits.TMR4IE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
}

// Why did the PIC start? (PCON flags; they are re-armed after reading)
static const char *Reset_Why(void) {
#ifdef SIM
    return "Start: power on";
#else
    uint8_t p = PCON;
    PCON = 0x0F;                // clear stack flags, set nBOR nPOR nRI nRMCLR
    if (!(p & 0x02)) return "Start: power on";
    if (!(p & 0x01)) return "Reset: BROWNOUT";  // supply dipped (buzzer/servo)
    if (p & 0x80)    return "Reset: STACK OVF";
    if (p & 0x40)    return "Reset: STACK UNF";
    if (!(p & 0x04)) return "Reset: RESET ins";
    if (!(p & 0x08)) return "Reset: MCLR pin";  // Snap / MCLR line
    return "Reset: other";
#endif
}

void Setup(void) {
    uint32_t t0;
    rst_why = Reset_Why();
    Pin_Clock_Config();
    Timers_Init();
    Servo_Init();
    i2c_Init();
    Oled_Init();
    Load_All();

    // Holding the button at power-on for 3 s = factory reset
    if (BUTTON == 0) {
        Big("RESET?");
        Text(3, "Hold 3s = reset");
        t0 = Millis();
        while (BUTTON == 0 && Millis() - t0 < 3000) WAIT_TICK();
        if (BUTTON == 0) {
            Factory_Reset();
            Beep(BZ_SAVED);
            Text(3, "Reset done");
            while (BUTTON == 0) WAIT_TICK();
        }
        btn_raw = 0; btn_down = 0;
    } else {
        Big("IR LOCK");
        Text(3, " Rhythm lock");
        Text(4, rst_why);
        Beep(BZ_KEY);
        t0 = Millis();
        while (Millis() - t0 < 1500) WAIT_TICK();
    }

    // Power-up: 1. remote setup  2. code setup  3. locked
    ret_st = ST_LOCKED;
    boot_flow = 1;
    Learn_Start();
    Text(4, rst_why);           // stays until the first key comes in
}

void Loop_Once(void) {
    uint32_t now = Millis();

    IR_Poll();
    Button_Poll(now);
    // Read the clock again: IR_Poll / Button_Poll may have just stamped
    // learn_last or state_t with a time a few ms AFTER the first read. With
    // the old "now" that came out negative, wrapped to ~4 billion and fired
    // the 30 s timeouts at once (remote setup jumped back to "Press 1").
    now = Millis();

    if (state == ST_LEARN) {
        if ((int32_t)(now - learn_last) >= (int32_t)LEARN_TIMEOUT_MS) {
            Load_Keys();                // nothing saved
            if (Have_Remote()) Learn_Done("Kept saved remote");
            else Learn_Start();         // no remote at all: keep asking
        }
    } else {
        Entry_Poll(now);
        if ((state >= ST_SET && state != ST_LEARN) && en_n == 0 &&
            (int32_t)(now - state_t) >= (int32_t)LEARN_TIMEOUT_MS) {
            Beep(BZ_ERR);               // walked away while setting a code
            Set_Done("Kept saved code");
        }
    }

#if METRO_TICK
    // Metronome tick on every new bar while a code is being typed.
    // Low tone + double blip, so it never sounds like a key beep.
    if (metro_beat != tick_beat) {
        tick_beat = metro_beat;
        if (en_n && state != ST_LEARN && !bz_ptr) Beep_At(BZ_TICK, TONE_LO_PR, TONE_LO_CON);
    }
#endif

    if (msg_on && (int32_t)(now - msg_until) >= 0) {
        msg_on = 0;
        Hint();
        if (!en_n) Idle_Rows();
    }
    Metro_Update();
}

#ifndef SIM
void main(void) {
    Setup();
    while (1) Loop_Once();
}
#endif
