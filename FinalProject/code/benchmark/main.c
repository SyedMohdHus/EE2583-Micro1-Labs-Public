/*
 * File:   main.c   (final project: IR Remote Security Lock)
 * MID-PROJECT BENCHMARK BUILD
 *
 * What this build shows:
 *   1. IR receiver decodes TV remote presses (NEC / Samsung style remotes)
 *      and shows the 32-bit button code + command byte on the OLED
 *   2. Shows the time between presses in ms (groundwork for the rhythm password)
 *   3. Buzzer beeps on every press
 *   4. Push button toggles the servo latch LOCKED / UNLOCKED (green/red LED)
 *   Held buttons (NEC repeat frames) are ignored, so holding a key = one press.
 *
 * Target : bare PIC16F1829 on our own board (also runs on the Viva 5.4)
 * Clock  : 4 MHz internal, XC8 v3.10, programmed with the Snap (LVP)
 *
 * Pins (PDIP-20 pin number in brackets):
 *   RA2 [17]  IR receiver OUT  (INT pin, falling edges)
 *   RA4 [3]   push button to GND (internal weak pull-up)
 *   RC5 [5]   servo signal (CCP1 PWM, ~61 Hz)
 *   RC4 [6]   buzzer, through 1k to a 2N3904 base
 *   RC0 [16]  green LED (unlocked), 330 ohm to GND
 *   RC1 [15]  red LED (locked), 330 ohm to GND
 *   RB4 [13]  OLED SDA,   RB6 [11] OLED SCL
 *   RA0 [19] ICSPDAT, RA1 [18] ICSPCLK, RA3 [4] MCLR  -> Snap header
 *
 * Timers:
 *   TMR0 = 1 ms tick (ms_ticks), used for press-to-press gap timing
 *   TMR1 = 1 us free-run, measures time between IR falling edges
 *   TMR2 = servo PWM time base
 */

#include <xc.h>
#include <stdio.h>
#include "i2c.h"
#include "SSD1306.h"

// CONFIG1
#pragma config FOSC = INTOSC    // internal oscillator, RA4/RA5 are I/O
#pragma config WDTE = OFF       // Watchdog off
#pragma config PWRTE = ON       // Power-up timer on (good for a standalone board)
#pragma config MCLRE = ON       // MCLR pin is reset (10k pull-up on our board)
#pragma config CP = OFF
#pragma config CPD = OFF
#pragma config BOREN = ON       // Brown-out reset (servo can sag the supply)
#pragma config CLKOUTEN = OFF
#pragma config IESO = OFF
#pragma config FCMEN = OFF

// CONFIG2
#pragma config WRT = OFF
#pragma config PLLEN = OFF
#pragma config STVREN = ON
#pragma config BORV = LO
#pragma config LVP = ON         // Snap programs in LVP mode

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000.0    /*for 4mhz*/
#endif

// ---------- pins ----------
#define BUZZER      LATCbits.LATC4
#define LED_GREEN   LATCbits.LATC0
#define LED_RED     LATCbits.LATC1
#define BUTTON      PORTAbits.RA4       // 0 = pressed

// ---------- servo ----------
// PWM step = 16 us (4 MHz, TMR2 prescale 64). 62 = 1.0 ms, 94 = 1.5 ms, 125 = 2.0 ms
// Tweak these two after you see which way your latch moves.
#define SERVO_LOCK      62
#define SERVO_UNLOCK    125

// ---------- IR timing windows (us, falling edge to falling edge) ----------
#define IR_START_MIN    12500   // NEC leader 9 ms + 4.5 ms = 13.5 ms
#define IR_START_MAX    14500
#define IR_SSTART_MIN   8500    // Samsung leader 4.5 ms + 4.5 ms = 9 ms
#define IR_SSTART_MAX   9800
#define IR_REPEAT_MIN   10500   // NEC repeat 9 ms + 2.25 ms = 11.25 ms
#define IR_REPEAT_MAX   12000
#define IR_ZERO_MIN     800     // logic 0 = 1.125 ms
#define IR_ZERO_MAX     1500
#define IR_ONE_MIN      1700    // logic 1 = 2.25 ms
#define IR_ONE_MAX      2800

// ---------- shared with the ISR ----------
volatile unsigned long ms_ticks = 0;    // 1 ms counter
volatile unsigned long ir_code = 0;     // last full code
volatile __bit ir_ready = 0;            // new code waiting
volatile __bit ir_repeat = 0;           // repeat frame seen (button held)

static unsigned long ir_data = 0;       // code being built
static unsigned char ir_bits = 0;
static __bit ir_receiving = 0;
static __bit ir_timeout = 0;

void Pin_Clock_Config(void);
void Timers_Init(void);
void Servo_Init(void);
void Servo_Set(unsigned int val);
void Beep(unsigned int ms);
unsigned long Millis(void);
void OLED_Text(char row, char col, const char *s);
void Show_Lock(char locked);

// =====================================================================
void __interrupt() ISR(void) {
    unsigned int t;

    // TMR0: 1 ms tick
    if (TMR0IE && TMR0IF) {
        TMR0IF = 0;
        TMR0 += 6;              // 250 counts of 4 us = 1 ms
        ms_ticks++;
    }

    // TMR1 overflow: 65 ms with no edges -> drop any half-received code
    if (TMR1IE && TMR1IF) {
        TMR1IF = 0;
        ir_timeout = 1;
        ir_receiving = 0;
    }

    // RA2 falling edge from the IR receiver
    if (INTE && INTF) {
        INTF = 0;
        TMR1ON = 0;
        t = ((unsigned int)TMR1H << 8) | TMR1L;
        TMR1H = 0;
        TMR1L = 0;
        TMR1ON = 1;

        if (ir_timeout) {               // first edge after a long quiet time
            ir_timeout = 0;
            return;
        }

        if ((t >= IR_START_MIN && t <= IR_START_MAX) ||
            (t >= IR_SSTART_MIN && t <= IR_SSTART_MAX)) {
            ir_receiving = 1;           // leader: start a new code
            ir_bits = 0;
            ir_data = 0;
        } else if (t >= IR_REPEAT_MIN && t <= IR_REPEAT_MAX) {
            ir_repeat = 1;              // button is being held
            ir_receiving = 0;
        } else if (ir_receiving) {
            ir_data >>= 1;              // NEC sends LSB first
            if (t >= IR_ONE_MIN && t <= IR_ONE_MAX) {
                ir_data |= 0x80000000UL;
            } else if (t < IR_ZERO_MIN || t > IR_ZERO_MAX) {
                ir_receiving = 0;       // junk timing, throw it away
                return;
            }
            if (++ir_bits == 32) {
                ir_code = ir_data;
                ir_ready = 1;
                ir_receiving = 0;
            }
        }
    }
}

// =====================================================================
void main(void) {
    char buf[17];
    unsigned long code, now, gap;
    unsigned long last_press = 0;
    unsigned int presses = 0;
    char locked = 1;

    Pin_Clock_Config();
    Timers_Init();
    Servo_Init();
    i2c_Init();
    SSD1306_Init();
    SSD1306_Fill(0);

    OLED_Text(0, 0, "IR LOCK");
    OLED_Text(1, 0, "Benchmark test");
    OLED_Text(3, 0, "Press a remote");
    OLED_Text(4, 0, "button...");
    Show_Lock(locked);
    Beep(100);

    while (1) {
        // ----- new IR button press -----
        if (ir_ready) {
            GIE = 0;
            code = ir_code;
            ir_ready = 0;
            GIE = 1;
            now = Millis();
            gap = presses ? (now - last_press) : 0;
            if (gap > 999999UL) gap = 999999UL;   // keep it on screen
            last_press = now;
            presses++;

            sprintf(buf, "Code:%08lX   ", code);
            OLED_Text(3, 0, buf);
            sprintf(buf, "Btn:%02X  #%-5u", (unsigned char)(code >> 16), presses);
            OLED_Text(4, 0, buf);
            sprintf(buf, "Gap:%-6lu ms  ", gap);
            OLED_Text(5, 0, buf);
            Beep(40);
        }

        // held button: ignore (one press = one entry later on)
        if (ir_repeat) ir_repeat = 0;

        // ----- push button toggles the latch -----
        if (BUTTON == 0) {
            __delay_ms(30);                     // debounce
            if (BUTTON == 0) {
                locked = !locked;
                Show_Lock(locked);
                if (locked) Beep(150);
                else { Beep(60); __delay_ms(60); Beep(60); }
                while (BUTTON == 0);            // wait for release
                __delay_ms(30);
            }
        }
    }
}

// =====================================================================
void Show_Lock(char locked) {
    if (locked) {
        Servo_Set(SERVO_LOCK);
        LED_RED = 1;  LED_GREEN = 0;
        OLED_Text(7, 0, "Latch: LOCKED  ");
    } else {
        Servo_Set(SERVO_UNLOCK);
        LED_RED = 0;  LED_GREEN = 1;
        OLED_Text(7, 0, "Latch: UNLOCKED");
    }
}

// Write a string with the 8x8 font in ONE I2C transfer (much faster than
// SSD1306_Out8, which sends every byte as its own transfer)
void OLED_Text(char row, char col, const char *s) {
    char i, c;
    SSD1306_Set_Cursor(row, col << 3);
    i2c_Start();
    i2c_Write(0x78);            // OLED address
    i2c_Write(0x40);            // data stream follows
    while ((c = *s++) != 0) {
        c -= 0x20;
        for (i = 0; i < 8; i++)
            i2c_Write(SSD1306_Font8x8[c][i]);
    }
    i2c_Stop();
}

void Beep(unsigned int ms) {
    BUZZER = 1;
    while (ms--) __delay_ms(1);
    BUZZER = 0;
}

unsigned long Millis(void) {
    unsigned long m;
    GIE = 0;
    m = ms_ticks;
    GIE = 1;
    return m;
}

void Servo_Init(void) {
    TRISCbits.TRISC5 = 1;       // keep pin off while PWM is set up
    PR2 = 255;                  // period = 256 * 64 us = 16.4 ms (~61 Hz)
    CCP1CON = 0x0C;             // PWM mode, single output on P1A (RC5)
    CCPTMRS = 0x00;             // CCP1 runs on Timer 2
    Servo_Set(SERVO_LOCK);
    TMR2IF = 0;
    T2CON = 0b00000111;         // TMR2 on, 1:64 prescale
    while (!TMR2IF);            // wait one period
    TRISCbits.TRISC5 = 0;       // servo signal out
}

// val = pulse width in 16 us steps (10-bit duty)
void Servo_Set(unsigned int val) {
    CCPR1L = (unsigned char)(val >> 2);
    CCP1CONbits.DC1B = val & 0x03;
}

void Timers_Init(void) {
    // OPTION_REG: weak pull-ups on, INT on falling edge, TMR0 Fosc/4, 1:4 prescale
    OPTION_REG = 0b00000001;
    WPUA = 0x10;                // pull-up only on RA4 (button)
    TMR0 = 6;
    TMR0IF = 0;
    TMR0IE = 1;

    // TMR1: Fosc/4 = 1 MHz, 1:1 -> 1 us per count, overflows every 65.5 ms
    T1CON = 0x01;
    T1GCON = 0x00;
    TMR1H = 0; TMR1L = 0;
    TMR1IF = 0;
    TMR1IE = 1;
    ir_timeout = 1;

    INTF = 0;
    INTE = 1;                   // RA2 external interrupt
    PEIE = 1;
    GIE = 1;
}

void Pin_Clock_Config(void) {
    OSCCON = 0x68;              // HFINTOSC 4 MHz, no PLL
    ANSELA = 0x00;              // all digital (RA2 must be digital for INT)
    ANSELB = 0x00;
    ANSELC = 0x00;
    LATA = 0x00;
    LATB = 0x00;
    LATC = 0x00;
    TRISA = 0b00011111;         // RA0-RA4 inputs (ICSP, IR, button), RA5 out
    TRISB = 0b11110000;         // RB4 and RB6 inputs for I2C
    TRISC = 0b11101100;         // RC0, RC1, RC4 outputs (RC5 set by Servo_Init)
}
