/*
 * main.c   IR lock SERVO RANGE TEST (PIC16F1829, Viva 5.4, XC8 v3.10, Snap)
 *
 * Tap the button (RA4) to toggle LOCKED / UNLOCKED. Nothing else runs:
 * no IR, no OLED, no buzzer. Same servo setup and pulse widths as the
 * final code, so what you see here is what the lock does.
 *   LOCKED   = SERVO_LOCK   pulse, red LED (RC1) on
 *   UNLOCKED = SERVO_UNLOCK pulse, green LED (RC0) on
 * Starts LOCKED. To try other positions change the two numbers below
 * (16 us per step: 62 = 1.0 ms, 125 = 2.0 ms, 150 = 2.4 ms, max ~156 = 2.5 ms)
 * and copy the ones that work into the final main.c.
 */
#include <xc.h>
#include <stdint.h>

#pragma config FOSC = INTOSC, WDTE = OFF, PWRTE = ON, MCLRE = ON, CP = OFF
#pragma config CPD = OFF, BOREN = ON, CLKOUTEN = OFF, IESO = OFF, FCMEN = OFF
#pragma config WRT = OFF, PLLEN = OFF, STVREN = ON, BORV = LO, LVP = ON

#define _XTAL_FREQ 4000000

#define SERVO_LOCK      150     // same as final code: 2.4 ms
#define SERVO_UNLOCK    62      // same as final code: 1.0 ms

#define LED_GREEN   LATCbits.LATC0
#define LED_RED     LATCbits.LATC1
#define BUTTON      PORTAbits.RA4       // 0 = pressed

static void Servo_Set(uint8_t val) {
    CCPR1L = val >> 2;
    CCP1CON = (uint8_t)((CCP1CON & 0xCF) | ((val & 0x03) << 4));
}

static void Latch(uint8_t open) {
    Servo_Set(open ? SERVO_UNLOCK : SERVO_LOCK);
    LED_GREEN = open ? 1 : 0;
    LED_RED   = open ? 0 : 1;
}

void main(void) {
    uint8_t open = 0;

    OSCCON = 0x68;              // 4 MHz internal
    ANSELA = 0; ANSELB = 0; ANSELC = 0;
    LATA = 0x20;                // RA5 high = Viva RGB green off
    LATB = 0; LATC = 0;         // buzzer (RC4) off
    TRISA = 0b00011111;
    TRISB = 0b11110000;
    TRISC = 0b11101100;         // RC0, RC1, RC4 out
    OPTION_REG = 0b00000001;    // pull-ups on
    WPUA = 0x10;                // pull-up on RA4

    // Servo PWM on RC5 (CCP1), TMR2 1:64, PR2 255 = 16.4 ms frame
    TRISCbits.TRISC5 = 1;
    PR2 = 255;
    CCP1CON = 0x0C;
    CCPTMRS = 0x00;
    Servo_Set(SERVO_LOCK);
    PIR1bits.TMR2IF = 0;
    T2CON = 0b00000111;
    while (!PIR1bits.TMR2IF);
    TRISCbits.TRISC5 = 0;

    Latch(0);                   // start LOCKED

    while (1) {
        if (BUTTON == 0) {
            __delay_ms(30);                 // debounce
            if (BUTTON == 0) {
                open = !open;
                Latch(open);
                while (BUTTON == 0);        // wait for let go
                __delay_ms(30);
            }
        }
    }
}
