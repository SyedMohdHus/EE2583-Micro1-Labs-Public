/*
 * PIC16F1829 OLED display for the ATmega IR test bench (Viva 5.4 board)
 *
 * The ATmega decodes the IR remote and sends one text line per press
 * on its D3 pin at 9600 baud. This program reads it on RB5 (EUSART RX)
 * and shows it on the SSD1306 OLED.
 *
 * Line format:  key|protocol|address|command|raw|count\n
 *               H\n  = button held
 *
 * Pins : RB5 <- ATmega D3 (serial in)
 *        RB4 OLED SDA, RB6 OLED SCL
 * Files: main.c + font8x8.h. XC8 v3.10, Snap as the hardware tool.
 */

#include <xc.h>
#include <stdint.h>
#include "font8x8.h"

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
#pragma config WRT = OFF
#pragma config PLLEN = OFF
#pragma config STVREN = ON
#pragma config BORV = LO
#pragma config LVP = ON

#define _XTAL_FREQ 4000000

// ---------------------------------------------------------------------
// Serial in (interrupt fills a ring buffer so OLED writes don't lose bytes)
// ---------------------------------------------------------------------
#define RXBUF 64
volatile uint8_t rx_buf[RXBUF];
volatile uint8_t rx_head = 0;
uint8_t rx_tail = 0;

void __interrupt() isr(void) {
    if (PIR1bits.RCIF) {
        if (RCSTAbits.OERR) {           // overrun, restart the receiver
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        uint8_t c = RCREG;
        uint8_t next = (uint8_t)((rx_head + 1) % RXBUF);
        if (next != rx_tail) {
            rx_buf[rx_head] = c;
            rx_head = next;
        }
    }
}

static int16_t Rx_Get(void) {           // -1 = nothing waiting
    uint8_t c;
    if (rx_tail == rx_head) return -1;
    c = rx_buf[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1) % RXBUF);
    return c;
}

static void Uart_Init(void) {
    APFCON0bits.RXDTSEL = 0;            // RX on RB5
    ANSELBbits.ANSB5 = 0;
    TRISBbits.TRISB5 = 1;
    BAUDCONbits.BRG16 = 1;
    TXSTAbits.BRGH = 1;
    SPBRGH = 0;
    SPBRGL = 103;                       // 4 MHz / (4 x 104) = 9615 baud
    TXSTAbits.SYNC = 0;
    RCSTAbits.SPEN = 1;
    RCSTAbits.CREN = 1;
    PIE1bits.RCIE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
}

// ---------------------------------------------------------------------
// I2C + OLED (same as FinalProject/code/final/main.c)
// ---------------------------------------------------------------------
static void i2c_Idle(void) {
    uint16_t n = 1500;
    while (((SSP1CON2 & 0x1F) || (SSP1STAT & 0x04)) && --n);
}

static void i2c_Init(void) {
    TRISBbits.TRISB4 = 1;
    TRISBbits.TRISB6 = 1;
    SSP1CON1 = 0b00101000;
    SSP1CON2 = 0x00;
    SSP1ADD = 9;                        // 100 kHz
    SSP1STAT = 0b11000000;
}

static void i2c_Start(void) { i2c_Idle(); SSP1CON2bits.SEN = 1; }
static void i2c_Stop(void)  { i2c_Idle(); SSP1CON2bits.PEN = 1; }
static void i2c_Write(uint8_t d) { i2c_Idle(); SSP1BUF = d; }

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

// 16-character row, padded with spaces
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

// Double-size text on pages 0-1, centered, max 8 characters
static void Big(const char *s) {
    uint8_t len = 0, half, i, col, lead, v;
    char c;
    while (s[len] && len < 8) len++;
    lead = (uint8_t)((8 - len) * 8);
    for (half = 0; half < 2; half++) {
        Oled_At(half, 0);
        for (i = 0; i < lead; i++) i2c_Write(0);
        for (col = 0; col < len; col++) {
            c = s[col];
            if (c < ' ' || c > '~') c = '?';
            for (i = 0; i < 8; i++) {
                v = FONT8[c - 32][i];
                v = Stretch(half ? (v >> 4) : (v & 0x0F));
                i2c_Write(v);
                i2c_Write(v);
            }
        }
        for (i = (uint8_t)(lead + len * 16); i < 128; i++) i2c_Write(0);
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
    __delay_ms(100);                    // let the OLED power up
    i2c_Start();
    i2c_Write(0x78);
    i2c_Write(0x00);
    for (i = 0; i < sizeof(OLED_INIT); i++) i2c_Write(OLED_INIT[i]);
    i2c_Stop();
    for (i = 0; i < 8; i++) Text(i, "");
}

// ---------------------------------------------------------------------
// Parse a line and draw it
// ---------------------------------------------------------------------
#define LINE_MAX 48
char line[LINE_MAX];
uint8_t line_len = 0;

// Copy "pre" then src into dst (max 16 chars + end)
static void Join(char *dst, const char *pre, const char *src) {
    uint8_t n = 0;
    while (*pre && n < 16) dst[n++] = *pre++;
    while (*src && n < 16) dst[n++] = *src++;
    dst[n] = 0;
}

static void Show_Line(void) {
    char *field[6];
    uint8_t nf = 1, i;
    char row[17];

    if (line_len == 1 && line[0] == 'H') {   // button held
        Text(7, "   (held)");
        return;
    }

    // split on '|'
    field[0] = line;
    for (i = 0; i < line_len && nf < 6; i++) {
        if (line[i] == '|') {
            line[i] = 0;
            field[nf++] = &line[i + 1];
        }
    }
    if (nf < 6) {                       // garbled line, show what came in
        Text(7, "bad line");
        return;
    }

    Big(field[0]);                      // key: 5, VOL+, ? ...
    Text(2, "");
    Join(row, "", field[1]);       Text(3, row);   // protocol
    Join(row, "Addr 0x", field[2]); Text(4, row);
    Join(row, "Cmd  0x", field[3]); Text(5, row);
    Join(row, "Raw ", field[4]);   Text(6, row);
    Join(row, "Press #", field[5]); Text(7, row);
}

void main(void) {
    int16_t c;

    OSCCON = 0x68;                      // 4 MHz internal
    ANSELA = 0x00;
    ANSELB = 0x00;
    ANSELC = 0x00;
    LATA = 0x20;                        // RA5 high = Viva green LED off
    TRISA = 0b00011111;
    TRISB = 0b11110000;                 // RB4, RB5, RB6, RB7 in
    TRISC = 0xFF;

    i2c_Init();
    Oled_Init();
    Big("IR TEST");
    Text(3, "Waiting for");
    Text(4, "ATmega on RB5...");
    Uart_Init();

    while (1) {
        c = Rx_Get();
        if (c < 0) continue;
        if (c == '\r') continue;
        if (c == '\n') {
            line[line_len] = 0;
            if (line_len) Show_Line();
            line_len = 0;
        } else if (line_len < LINE_MAX - 1) {
            line[line_len++] = (char)c;
        }
    }
}
