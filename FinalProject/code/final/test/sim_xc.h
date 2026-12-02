/* Fake PIC16F1829 registers so main.c can run on a PC (gcc -DSIM). */
#ifndef SIM_XC_H
#define SIM_XC_H
#include <stdint.h>
#define __interrupt()
typedef struct { unsigned GIE:1, PEIE:1, TMR0IE:1, INTE:1, TMR0IF:1, INTF:1; } intcon_t;
typedef struct { unsigned TMR1ON:1; } t1con_t;
typedef struct { unsigned RA2:1, RA4:1; } porta_t;
typedef struct { unsigned LATC0:1, LATC1:1, LATC4:1; } latc_t;
typedef struct { unsigned TRISB4:1, TRISB6:1; } trisb_t;
typedef struct { unsigned TRISC5:1; } trisc_t;
typedef struct { unsigned TMR2IF:1; } pir1_t;
typedef struct { unsigned TMR4IF:1; } pir3_t;
typedef struct { unsigned TMR4IE:1; } pie3_t;
typedef struct { unsigned TMR4ON:1; } t4con_t;
extern intcon_t INTCONbits; extern t1con_t T1CONbits; extern porta_t PORTAbits;
extern latc_t LATCbits; extern trisb_t TRISBbits; extern trisc_t TRISCbits; extern pir1_t PIR1bits;
extern pir3_t PIR3bits; extern pie3_t PIE3bits; extern t4con_t T4CONbits;
extern uint8_t OPTION_REG, TMR0, TMR1H, TMR1L, T1CON, T1GCON, OSCCON, ANSELA, ANSELB, ANSELC,
  LATA, LATB, LATC, TRISA, TRISB, TRISC, WPUA, PR2, CCP1CON, CCPTMRS, CCPR1L, T2CON, T4CON, PR4, TMR4;
void i2c_Init(void); void i2c_Start(void); void i2c_Stop(void); void i2c_Write(unsigned char);
uint8_t EE_Read(uint8_t a); void EE_Write(uint8_t a, uint8_t v);
#endif
