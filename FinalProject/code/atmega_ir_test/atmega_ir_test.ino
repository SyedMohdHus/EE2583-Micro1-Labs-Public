// ATmega328P IR test bench (Viva 5.4 board, Arduino IDE board = "Arduino Uno")
// Reads an IR remote, prints what it decoded on the Serial Monitor (115200),
// and sends the same info to the PIC on D3 (9600 baud) so the PIC can show
// it on the OLED. The PIC program is in pic_oled_display/.
//
// Wiring:
//   IR receiver OUT -> D2, VCC -> 5V, GND -> GND
//   ATmega D3 -> PIC RB5 (same jumper as Lab 3)
// Unplug the receiver's OUT from PIC RA2 first (or use a second receiver).
//
// Library: IRremote 4.x (Tools > Manage Libraries > search "IRremote" > Install)
//
// Line sent to the PIC for each new press (ends with \n):
//   key|protocol|address|command|raw|count      e.g.  5|Samsung|707|9|F6090707|12
// A held button sends just:  H

#include <IRremote.hpp>
#include <SoftwareSerial.h>

const uint8_t IR_PIN = 2;
const uint8_t PIC_TX_PIN = 3;   // to PIC RB5 (EUSART RX)
const uint8_t PIC_RX_PIN = 4;   // not used, SoftwareSerial just needs a pin

SoftwareSerial toPic(PIC_RX_PIN, PIC_TX_PIN);

unsigned long pressCount = 0;

// Name of the button, for a Samsung TV code or an LG TV code (NEC).
// Anything else comes back as "?" and you still see the raw code.
const char *keyName(uint8_t proto, uint16_t addr, uint16_t cmd) {
  if (proto == SAMSUNG && addr == 0x0707) {
    switch (cmd) {
      case 0x04: return "1";  case 0x05: return "2";  case 0x06: return "3";
      case 0x08: return "4";  case 0x09: return "5";  case 0x0A: return "6";
      case 0x0C: return "7";  case 0x0D: return "8";  case 0x0E: return "9";
      case 0x11: return "0";
      case 0x02: return "POWER";
      case 0x07: return "VOL+"; case 0x0B: return "VOL-";
      case 0x12: return "CH+";  case 0x10: return "CH-";
      case 0x0F: return "MUTE";
    }
  }
  if (proto == NEC && addr == 0x04) {   // LG TV
    if (cmd >= 0x10 && cmd <= 0x19) {
      static char d[2];
      d[0] = '0' + (cmd - 0x10);
      d[1] = 0;
      return d;
    }
    switch (cmd) {
      case 0x08: return "POWER";
      case 0x02: return "VOL+"; case 0x03: return "VOL-";
      case 0x00: return "CH+";  case 0x01: return "CH-";
      case 0x09: return "MUTE";
    }
  }
  return "?";
}

void setup() {
  Serial.begin(115200);
  toPic.begin(9600);
  delay(200);
  Serial.println();
  Serial.println(F("=== ATmega IR test bench ==="));
  Serial.print(F("IRremote version "));
  Serial.println(F(VERSION_IRREMOTE));
  Serial.println(F("IR on D2, sending to PIC on D3 at 9600"));

  // No LED feedback, so D13 is left alone
  IrReceiver.begin(IR_PIN, DISABLE_LED_FEEDBACK);

  toPic.print(F("-|ready|0|0|0|0\n"));
  Serial.println(F("Point the remote at the receiver and press buttons."));
  Serial.println();
}

void loop() {
  if (!IrReceiver.decode()) {
    return;
  }

  IRData &d = IrReceiver.decodedIRData;

  if (d.flags & IRDATA_FLAGS_IS_REPEAT) {
    Serial.println(F("  (repeat / held)"));
    toPic.print(F("H\n"));
  } else {
    pressCount++;
    const char *key = keyName(d.protocol, d.address, d.command);
    uint32_t raw = (uint32_t)d.decodedRawData;

    // Serial Monitor
    Serial.print(F("#"));
    Serial.print(pressCount);
    Serial.print(F("  Key: "));
    Serial.print(key);
    Serial.print(F("  Protocol: "));
    Serial.print(getProtocolString(d.protocol));
    Serial.print(F("  Addr: 0x"));
    Serial.print(d.address, HEX);
    Serial.print(F("  Cmd: 0x"));
    Serial.print(d.command, HEX);
    Serial.print(F("  Raw: 0x"));
    Serial.print(raw, HEX);
    Serial.print(F("  Bits: "));
    Serial.println(d.numberOfBits);

    if (d.protocol == UNKNOWN) {
      Serial.println(F("  Unknown protocol, raw timings:"));
      IrReceiver.printIRResultRawFormatted(&Serial, true);
    }
    if (d.flags & IRDATA_FLAGS_PARITY_FAILED) {
      Serial.println(F("  warning: parity check failed (bad read?)"));
    }

    // PIC
    toPic.print(key);
    toPic.print('|');
    toPic.print(getProtocolString(d.protocol));
    toPic.print('|');
    toPic.print(d.address, HEX);
    toPic.print('|');
    toPic.print(d.command, HEX);
    toPic.print('|');
    toPic.print(raw, HEX);
    toPic.print('|');
    toPic.print(pressCount);
    toPic.print('\n');
  }

  IrReceiver.resume();  // ready for the next one
}
