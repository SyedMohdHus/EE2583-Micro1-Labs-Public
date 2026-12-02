/*
 * main.c   IR Remote Rhythm Lock (final project)
 * HARDWARE TEST
 *
 * Flash this before the final code to check every part on its own.
 * Same pins and same OLED / IR / servo code as final/main.c, so if a part
 * works here it will work in the lock.
 *
 * Tap the button = next test. Hold it 2 s = back to test 1.
 *
 *   1 OLED     screen flips black/white every second (every pixel works?)
 *   2 BUTTON   shows UP / DOWN live and counts presses. 3 taps = next test
 *   3 LEDS     green, red, both, off, over and over
 *   4 BUZZER   0.5 s beeps, A = steady on, B = 2.7 kHz tone, taking turns.
 *              The louder one tells you if the buzzer is active or passive
 *   5 SERVO    LOCK (2.4 ms) 2 s, UNLOCK (1.0 ms) 2 s, over and over
 *   6 IR       every frame: protocol, leader times, address, command,
 *              good / bad / repeat counts, and how many times in a row the
 *              same code came in. RA2 live level on top (1 = idle, good)
 *   7 ALL      any good remote key toggles LOCKED / OPEN: servo, LEDs,
 *              beep and screen together (checks the supply under load)
 *   then back to 1
 *
 * Target : PIC16F1829 on the Viva 5.4 board, 4 MHz internal, XC8 v3.10, Snap
 * Files  : main.c + font8x8.h (don't add the course i2c.h / SSD1306.h)
 * Pins   : RA2 IR receiver OUT, RA4 button to GND, RC5 servo (CCP1),
 *          RC4 buzzer (1k -> 2N3904), RC0 green LED, RC1 red LED,
 *          RB4 OLED SDA, RB6 OLED SCL
 */

#include <xc.h>
#include <stdint.h>
#include "font8x8.h"

// CONFIG1
#pragma config FOSC = INTOSC
#pragma config WDTE = OFF
#pragma config PWRTE = ON
#pragma config MCLRE = ON
#pragma config CP = OFF
#pragma config CPD = OFF
#pragma config BOREN = ON
#pragma config CLKOUTEN = OFF
#pragma config IESO = OFF
#pragma config FCMEN = OFF
// CONFIG2
#pragma config WRT = OFF
#pragma config PLLEN = OFF
#pragma config STVREN = ON
#pragma config BORV = LO
#pragma config LVP = ON

#define _XTAL_FREQ 4000000

// ---- same settings as final/main.c ----
#define SERVO_LOCK      150     // PWM steps of 16 us: 150 = 2.4 ms (locked, pushed out further)
#define SERVO_UNLOCK    62      //                    62 = 1.0 ms (unlocked)
#define I2C_SPEED       9       // 100 kHz
#define BUZZ_ON         1       // 1 = RC4 high makes noise (2N3904). Set 0 if
                                // your buzzer module beeps when RC4 is LOW
#define IR_END_MS       10
#define IR_MAX          100

#define BUZZER      LATCbits.LATC4
#define LED_GREEN   LATCbits.LATC0
#define LED_RED     LATCbits.LATC1
#define BUTTON      PORTAbits.RA4       // 0 = pressed
#define IR_PIN      PORTAbits.RA2       // 0 = IR light seen

// ---- shared with the ISR ----
volatile uint32_t ms_ticks = 0;
volatile uint16_t ir_buf[IR_MAX];
volatile uint8_t  ir_n = 0, ir_len = 0, ir_idle = 0;
volatile uint8_t  ir_active = 0, ir_skip = 0, ir_ready = 0;

// ---- main loop ----
enum { T_OLED, T_BUTTON, T_LEDS, T_BUZZER, T_SERVO, T_IR, T_ALL, T_COUNT };
static uint8_t  test, phase, opened, last_pin;
static uint16_t presses, n_good, n_bad, n_rep, n_same;
static uint32_t t_test, t_phase, t_led, bz_off, last_code;
static uint8_t  btn_raw, btn_down, btn_held;
static uint32_t btn_t_raw, btn_t_down;
static char line[17];

// =====================================================================
// Interrupts (same as final/main.c minus metronome and buzzer player)
// =====================================================================
void __interrupt() ISR(void) {
    uint16_t t;

    if (INTCONbits.TMR0IE && INTCONbits.TMR0IF) {       // 1 ms tick
        INTCONbits.TMR0IF = 0;
        TMR0 += 6;
        ms_ticks++;
        if (ir_active) {
            if (ir_idle < 255) ir_idle++;
            if ((ir_idle >= IR_END_MS && IR_PIN) || ir_idle >= 120) {
                ir_active = 0;
                OPTION_REG &= ~0x40;
                INTCONbits.INTF = 0;
                if (!ir_skip && !ir_ready && ir_n >= 3) {
                    ir_len = ir_n;
                    ir_ready = 1;
                }
            }
        }
    }

    if (INTCONbits.INTE && INTCONbits.INTF) {           // RA2 edge
        INTCONbits.INTF = 0;
        T1CONbits.TMR1ON = 0;
        t = ((uint16_t)TMR1H << 8) | TMR1L;
        TMR1H = 0;
        TMR1L = 0;
        T1CONbits.TMR1ON = 1;
        OPTION_REG ^= 0x40;
        ir_idle = 0;
        if (!ir_active) {
            ir_active = 1;
            ir_n = 0;
            ir_skip = ir_ready;
        } else if (!ir_skip && ir_n < IR_MAX) {
            ir_buf[ir_n++] = t;
        }
    }
}

// =====================================================================
// Helpers
// =====================================================================
static uint32_t Millis(void) {
    uint32_t m;
    INTCONbits.GIE = 0;
    m = ms_ticks;
    INTCONbits.GIE = 1;
    return m;
}

static void Beep(uint16_t ms) {
    BUZZER = BUZZ_ON;
    bz_off = Millis() + ms;
}

// Square wave on the buzzer pin, ~2.7 kHz (blocks). A passive buzzer is
// loudest at its resonance (2-4 kHz); an active one is loudest held steady.
static void Tone(uint16_t ms) {
    uint16_t n = ms * 3;                // ~3 cycles per ms at 2.7 kHz
    while (n--) {
        BUZZER = BUZZ_ON;
        __delay_us(170);
        BUZZER = !BUZZ_ON;
        __delay_us(170);
    }
}

static void Servo_Set(uint8_t val) {
    CCPR1L = val >> 2;
    CCP1CON = (uint8_t)((CCP1CON & 0xCF) | ((val & 0x03) << 4));
}

static void str_copy(char *d, const char *s) {
    while ((*d++ = *s++) != 0);
}

static void Hex2(char *d, uint8_t v) {
    const char *h = "0123456789ABCDEF";
    d[0] = h[v >> 4];
    d[1] = h[v & 15];
}

static void Dec(char *d, uint16_t v, uint8_t w) {  // w digits, leading spaces
    uint8_t i;
    if (w == 4 && v > 9999) v = 9999;
    for (i = w; i > 0; i--) {
        d[i - 1] = (v || i == w) ? (char)('0' + v % 10) : ' ';
        v /= 10;
    }
}

static void Label(const char *s) {          // line = s padded with spaces
    uint8_t i;
    for (i = 0; i < 16; i++) line[i] = ' ';
    line[16] = 0;
    for (i = 0; s[i] && i < 16; i++) line[i] = s[i];
}

// =====================================================================
// I2C + OLED (copied from final/main.c)
// =====================================================================
static void i2c_Idle(void) {
    uint16_t n = 1500;
    while (((SSP1CON2 & 0x1F) || (SSP1STAT & 0x04)) && --n);
}
static void i2c_Init(void) {
    TRISBbits.TRISB4 = 1;
    TRISBbits.TRISB6 = 1;
    SSP1CON1 = 0b00101000;
    SSP1CON2 = 0x00;
    SSP1ADD = I2C_SPEED;
    SSP1STAT = 0b11000000;
}
static void i2c_Start(void) { i2c_Idle(); SSP1CON2bits.SEN = 1; }
static void i2c_Stop(void)  { i2c_Idle(); SSP1CON2bits.PEN = 1; }
static void i2c_Write(uint8_t d) { i2c_Idle(); SSP1BUF = d; }

static void Oled_Cmd(uint8_t c) {
    i2c_Start(); i2c_Write(0x78); i2c_Write(0x00); i2c_Write(c); i2c_Stop();
}

static void Oled_At(uint8_t page, uint8_t x) {
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x00);
    i2c_Write(0xB0 | page);
    i2c_Write(0x10 | (x >> 4));
    i2c_Write(x & 0x0F);
    i2c_Stop();
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x40);
}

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

static uint8_t Stretch(uint8_t b) {
    uint8_t r = 0, i;
    for (i = 0; i < 4; i++) if (b & (1 << i)) r |= (uint8_t)(3 << (2 * i));
    return r;
}

static void Big(const char *s) {            // pages 0-1, double size, centered
    uint8_t len = 0, half, i, col, lead, v;
    while (s[len] && len < 8) len++;
    lead = (8 - len) * 8;
    for (half = 0; half < 2; half++) {
        Oled_At(half, 0);
        for (i = 0; i < lead; i++) i2c_Write(0);
        for (col = 0; col < len; col++) {
            for (i = 0; i < 8; i++) {
                v = FONT8[s[col] - 32][i];
                v = Stretch(half ? (v >> 4) : (v & 0x0F));
                i2c_Write(v);
                i2c_Write(v);
            }
        }
        for (i = lead + len * 16; i < 128; i++) i2c_Write(0);
        i2c_Stop();
    }
}

const uint8_t OLED_INIT[] = {
    0xAE, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xFF,
    0xA4, 0xA6, 0xD5, 0x80, 0xD9, 0x25, 0xDB, 0x20, 0x22, 0x00, 0x07,
    0x20, 0x02, 0x8D, 0x14, 0xAF
};

static void Oled_Init(void) {
    uint8_t i;
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x00);
    for (i = 0; i < sizeof(OLED_INIT); i++) i2c_Write(OLED_INIT[i]);
    i2c_Stop();
}

static void Clear_All(void) {
    uint8_t p;
    for (p = 0; p < 8; p++) Text(p, "");
}

// =====================================================================
// IR decode (same rules as final/main.c for Samsung / NEC)
//   returns 0 = junk, 1 = NEC repeat, 2 = good 32-bit frame (code in *c),
//   3 = some other remote type (pulse count only)
// =====================================================================
static uint8_t IR_Decode(uint32_t *c) {
    uint8_t n = ir_len, i;
    uint16_t d;
    uint32_t code = 0;

    if (n <= 4) {
        if (ir_buf[0] > 7000 && ir_buf[1] > 1700 && ir_buf[1] < 3000) return 1;
        return 0;
    }
    if (ir_buf[0] > 3000 && ir_buf[1] > 3000 && ir_buf[1] < 6000) {
        if (n < 67) return 0;
        for (i = 2; i < 66; i += 2) {
            if (ir_buf[i] < 250 || ir_buf[i] > 1100) return 0;
            d = ir_buf[i + 1];
            if (d < 250 || d > 2500) return 0;
            code >>= 1;
            if (d > 1120) code |= 0x80000000UL;
        }
        if ((uint8_t)(code >> 16) != (uint8_t)~(uint8_t)(code >> 24)) return 0;
        *c = code;
        return 2;
    }
    return (n >= 12) ? 3 : 0;
}

// =====================================================================
// Test screens
// =====================================================================
static void Header(uint8_t n, const char *name) {
    Clear_All();
    str_copy(line, "Test X/7");
    line[5] = (char)('1' + n);
    Text(2, line);
    Big(name);
}

static void Show_Count(uint8_t page, const char *label, uint16_t v) {
    Label(label);
    Dec(line + 10, v, 5);
    Text(page, line);
}

static void Ir_Live(void) {                 // page 1: RA2 level
    last_pin = IR_PIN;
    Text(1, last_pin ? "RA2=1 idle (ok)" : "RA2=0 IR / stuck");
}

static void Ir_Counts(void) {
    Label("OK        Bad");          // OK nnnnn Bad nnnn
    Dec(line + 3, n_good, 5);
    Dec(line + 12, n_bad, 4);
    Text(6, line);
    Label("Rep     Same");             // Rep nnnn Same nnnn
    Dec(line + 3, n_rep, 4);
    Dec(line + 12, n_same, 4);
    Text(7, line);
}

static void Start_Test(uint8_t n) {
    test = n;
    phase = 0;
    t_test = t_phase = Millis();
    presses = 0;
    LED_GREEN = 0;
    LED_RED = 0;
    BUZZER = !BUZZ_ON;
    Oled_Cmd(0xA6);                         // normal (not inverted)
    INTCONbits.GIE = 0;
    ir_ready = 0;
    INTCONbits.GIE = 1;

    switch (n) {
    case T_OLED:
        Header(n, "OLED");
        Text(4, "Screen flips");
        Text(5, "every second.");
        Text(6, "All dots light?");
        Text(7, "Btn = next");
        break;
    case T_BUTTON:
        Header(n, "BUTTON");
        Text(4, "RA4: UP");
        Show_Count(5, "Presses", 0);
        Text(7, "3 taps = next");
        break;
    case T_LEDS:
        Header(n, "LEDS");
        Text(4, "GREEN on (RC0)");
        Text(7, "Btn = next");
        LED_GREEN = 1;
        break;
    case T_BUZZER:
        Header(n, "BUZZER");
        Text(4, "A: steady on");
        Text(5, "B: 2.7 kHz tone");
        Text(6, "Which is louder?");
        Text(7, "Btn = next");
        break;
    case T_SERVO:
        Header(n, "SERVO");
        Text(4, "LOCK   2.4 ms");
        Text(5, "RC5, 150 / 62");
        Text(7, "Btn = next");
        Servo_Set(SERVO_LOCK);
        break;
    case T_IR:
        n_good = n_bad = n_rep = n_same = 0;
        last_code = 0;
        Clear_All();
        Text(0, "6/7 IR + REMOTE");
        Ir_Live();
        Text(2, "Press any key");
        Text(4, "Btn = next");
        Ir_Counts();
        break;
    case T_ALL:
        opened = 0;
        Header(n, "LOCKED");
        Text(4, "Any remote key");
        Text(5, "= open / lock");
        Text(7, "Btn = start over");
        Servo_Set(SERVO_LOCK);
        LED_RED = 1;
        break;
    }
}

// One IR frame came in during test 6 or 7
static void Ir_Frame(void) {
    uint32_t code = 0;
    uint8_t r = IR_Decode(&code), b0, b1, b2, b3;

    if (test == T_ALL) {
        if (r != 2 || (code == last_code && Millis() - t_phase < 400)) {
            if (r == 2) t_phase = Millis();     // still held
            return;
        }
        last_code = code;
        t_phase = Millis();
        opened = !opened;
        Servo_Set(opened ? SERVO_UNLOCK : SERVO_LOCK);
        LED_GREEN = opened;
        LED_RED = !opened;
        Beep(opened ? 250 : 80);
        Big(opened ? "OPEN" : "LOCKED");
        str_copy(line, "Key cmd XX");
        Hex2(line + 8, (uint8_t)(code >> 16));
        Text(3, line);
        return;
    }

    // ---- test 6: show everything about the frame ----
    Label("Lead      /");              // leader mark / space in us
    Dec(line + 5, ir_buf[0], 5);
    Dec(line + 11, ir_buf[1], 5);
    Text(3, line);

    if (r == 2) {
        n_good++;
        if (code == last_code) n_same++; else n_same = 1;
        last_code = code;
        b0 = (uint8_t)code;
        b1 = (uint8_t)(code >> 8);
        b2 = (uint8_t)(code >> 16);
        b3 = (uint8_t)(code >> 24);
        Text(2, ir_buf[0] > 6500 ? "NEC/LG 32 bit OK" : "SAMSUNG 32bit OK");
        str_copy(line, "Addr XX XX");
        Hex2(line + 5, b0);
        Hex2(line + 8, b1);
        Text(4, line);
        str_copy(line, "Cmd  XX (~XX ok)");
        Hex2(line + 5, b2);
        Hex2(line + 11, b3);
        Text(5, line);
        LED_GREEN = 1;
        LED_RED = 0;
        t_led = Millis();
        Beep(40);
    } else {
        if (r == 1) { n_rep++; Text(2, "NEC repeat/held"); }
        else {
            n_bad++;
            Label(r == 3 ? "OTHER       edge" : "JUNK        edge");
            Dec(line + 6, ir_len, 5);
            Text(2, line);
            Text(4, "");
            Text(5, r == 3 ? "Not Samsung/NEC" : "Garbled / noise");
            LED_GREEN = 0;
            LED_RED = 1;
        }
    }
    Ir_Counts();
}

// Runs every loop for the test on screen
static void Test_Poll(uint32_t now) {
    uint32_t el = now - t_phase;

    switch (test) {
    case T_OLED:
        if (el >= 1000) {
            t_phase = now;
            phase ^= 1;
            Oled_Cmd(phase ? 0xA7 : 0xA6);  // inverse / normal
        }
        break;
    case T_BUTTON:
        if (btn_down != phase) {
            phase = btn_down;
            Text(4, phase ? "RA4: DOWN" : "RA4: UP");
        }
        break;
    case T_LEDS:
        if (el >= 700) {
            t_phase = now;
            phase = (phase + 1) & 3;
            LED_GREEN = (phase == 0 || phase == 2);
            LED_RED   = (phase == 1 || phase == 2);
            Text(4, phase == 0 ? "GREEN on (RC0)" : phase == 1 ? "RED on (RC1)" :
                    phase == 2 ? "BOTH on" : "BOTH off");
        }
        break;
    case T_BUZZER:
        if (el >= 1200) {               // A and B take turns, 0.5 s each
            phase ^= 1;
            Text(3, phase ? ">> A steady" : ">> B tone");
            if (phase) Beep(500);
            else { Tone(500); BUZZER = !BUZZ_ON; }
            t_phase = Millis();
        }
        break;
    case T_SERVO:
        if (el >= 2000) {
            t_phase = now;
            phase ^= 1;
            Servo_Set(phase ? SERVO_UNLOCK : SERVO_LOCK);
            Text(4, phase ? "UNLOCK 1.0 ms" : "LOCK   2.4 ms");
        }
        break;
    case T_IR:
        if (IR_PIN != last_pin && !ir_active) Ir_Live();
        if (LED_GREEN && now - t_led >= 150) LED_GREEN = 0;   // flash
        break;
    }
}

// Tap = next test (3 taps on the button test), hold 2 s = test 1
static void Button_Poll(uint32_t now) {
    uint8_t raw = !BUTTON;
    if (raw != btn_raw) { btn_raw = raw; btn_t_raw = now; return; }
    if (raw != btn_down && now - btn_t_raw >= 30) {
        btn_down = raw;
        if (raw) {
            btn_t_down = now;
            btn_held = 0;
            Beep(20);
        } else if (!btn_held) {
            if (test == T_BUTTON) {
                presses++;
                Show_Count(5, "Presses", presses);
                if (presses >= 3) Start_Test(T_LEDS);
            } else {
                Start_Test((test + 1) % T_COUNT);
            }
        }
        return;
    }
    if (btn_down && !btn_held && now - btn_t_down >= 2000) {
        btn_held = 1;
        Beep(300);
        Start_Test(T_OLED);
    }
}

// =====================================================================
// Setup (same as final/main.c)
// =====================================================================
static void Setup(void) {
    OSCCON = 0x68;              // 4 MHz internal
    ANSELA = 0x00;
    ANSELB = 0x00;
    ANSELC = 0x00;
    LATA = 0x20;                // Viva RGB green off
    LATB = 0x00;
    LATC = BUZZ_ON ? 0x00 : 0x10;
    TRISA = 0b00011111;
    TRISB = 0b11110000;
    TRISC = 0b11101100;

    OPTION_REG = 0b00000001;    // pull-ups on, INT falling edge, TMR0 1:4
    WPUA = 0x10;                // pull-up on RA4
    TMR0 = 6;
    INTCONbits.TMR0IF = 0;
    INTCONbits.TMR0IE = 1;
    T1CON = 0x01;               // TMR1 1 us
    T1GCON = 0x00;
    TMR1H = 0; TMR1L = 0;
    INTCONbits.INTF = 0;
    INTCONbits.INTE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;

    TRISCbits.TRISC5 = 1;       // servo PWM, ~61 Hz
    PR2 = 255;
    CCP1CON = 0x0C;
    CCPTMRS = 0x00;
    Servo_Set(SERVO_LOCK);
    PIR1bits.TMR2IF = 0;
    T2CON = 0b00000111;
    while (!PIR1bits.TMR2IF);
    TRISCbits.TRISC5 = 0;

    i2c_Init();
    Oled_Init();
    Clear_All();
    Big("HW TEST");
    Text(3, "IR rhythm lock");
    Text(5, "Tap = next test");
    Text(6, "Hold 2s = test 1");
    LED_GREEN = 1;              // both LEDs + a beep at power-on
    LED_RED = 1;
    BUZZER = BUZZ_ON;
    __delay_ms(100);
    BUZZER = !BUZZ_ON;
    __delay_ms(1400);
}

void main(void) {
    uint32_t now;
    Setup();
    Start_Test(T_OLED);
    while (1) {
        now = Millis();
        if (BUZZER == BUZZ_ON && (int32_t)(now - bz_off) >= 0) BUZZER = !BUZZ_ON;
        Button_Poll(now);
        if (ir_ready) {
            if (test == T_IR || test == T_ALL) Ir_Frame();
            INTCONbits.GIE = 0;
            ir_ready = 0;
            INTCONbits.GIE = 1;
        }
        Test_Poll(now);
    }
}
