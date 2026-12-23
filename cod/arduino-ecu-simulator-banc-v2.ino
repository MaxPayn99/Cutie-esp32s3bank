// v2: bitmap Mode01 include PID 0E; bitmap Mode09 anunta doar VIN (02), nu si CAL ID/CVN.
// Simulator ECU OBD-II pentru banc - Arduino + MCP2515
// Raspunde pe 7E8 la cereri 7DF / 7E0, CAN 500 kbps.
// Daca modulul MCP2515 are cristal de 8 MHz, schimba MCP_16MHZ in MCP_8MHZ.
#include <SPI.h>
#include <mcp_can.h>

#define CAN_CS 10
MCP_CAN CAN(CAN_CS);

const char VIN[] = "UU1LOGANTEST12345"; // 17 caractere
uint8_t vinOffset = 0;
bool vinActiv = false;

void trimite(uint8_t *d, uint8_t len) {
  CAN.sendMsgBuf(0x7E8, 0, len, d);
}

void raspunsScurt(uint8_t *payload, uint8_t len) {
  uint8_t d[8] = {0};
  d[0] = len;
  memcpy(&d[1], payload, len);
  trimite(d, 8);
}

void trimiteVinRest() {
  uint8_t seq = 1;
  while (vinOffset < 20) {
    uint8_t d[8] = {0};
    d[0] = 0x20 | seq;
    for (int i = 1; i < 8 && vinOffset < 20; i++, vinOffset++) {
      if (vinOffset < 3) {
        uint8_t h[3] = {0x49, 0x02, 0x01};
        d[i] = h[vinOffset];
      } else {
        d[i] = VIN[vinOffset - 3];
      }
    }
    trimite(d, 8);
    seq++;
    delay(5);
  }
  vinActiv = false;
}

void pornesteVin() {
  uint8_t d[8] = {0x10, 20, 0x49, 0x02, 0x01,
                  (uint8_t)VIN[0], (uint8_t)VIN[1], (uint8_t)VIN[2]};
  vinOffset = 6;
  vinActiv = true;
  trimite(d, 8); // asteptam Flow Control de la dongle
}

void procesare(uint8_t *d, uint8_t len) {
  if (len < 2) return;
  uint8_t pci = d[0] >> 4;
  if (pci == 3) {              // Flow Control
    if (vinActiv) trimiteVinRest();
    return;
  }
  if (pci != 0) return;        // doar Single Frame
  uint8_t n = d[0] & 0x0F;
  if (n == 0 || n > 7) return;
  uint8_t mode = d[1];
  uint8_t pid = (n > 1) ? d[2] : 0;
  unsigned long t = millis() / 1000;
  uint16_t rpm = 800 + (t % 20) * 100;       // 800..2700 rpm
  uint8_t viteza = (t % 10) * 6;             // 0..54 km/h

  if (mode == 0x01) {
    uint8_t r[7]; uint8_t rl = 0;
    switch (pid) {
      case 0x00: { uint8_t x[] = {0x41,0x00,0xB8,0x1F,0x80,0x11}; memcpy(r,x,6); rl=6; break; }
      case 0x01: { uint8_t x[] = {0x41,0x01,0x00,0x07,0x65,0x04}; memcpy(r,x,6); rl=6; break; }
      case 0x03: { uint8_t x[] = {0x41,0x03,0x02,0x00}; memcpy(r,x,4); rl=4; break; }
      case 0x04: { uint8_t x[] = {0x41,0x04,0x66}; memcpy(r,x,3); rl=3; break; }
      case 0x05: { uint8_t x[] = {0x41,0x05,130}; memcpy(r,x,3); rl=3; break; } // 90 C
      case 0x0C: { uint16_t v=rpm*4; uint8_t x[]={0x41,0x0C,(uint8_t)(v>>8),(uint8_t)v}; memcpy(r,x,4); rl=4; break; }
      case 0x0D: { uint8_t x[] = {0x41,0x0D,viteza}; memcpy(r,x,3); rl=3; break; }
      case 0x0E: { uint8_t x[] = {0x41,0x0E,140}; memcpy(r,x,3); rl=3; break; }
      case 0x0F: { uint8_t x[] = {0x41,0x0F,65}; memcpy(r,x,3); rl=3; break; }  // 25 C
      case 0x10: { uint8_t x[] = {0x41,0x10,0x01,0xF4}; memcpy(r,x,4); rl=4; break; }
      case 0x11: { uint8_t x[] = {0x41,0x11,0x33}; memcpy(r,x,3); rl=3; break; }
      case 0x1C: { uint8_t x[] = {0x41,0x1C,0x06}; memcpy(r,x,3); rl=3; break; }
      case 0x20: { uint8_t x[] = {0x41,0x20,0x80,0x00,0x00,0x00}; memcpy(r,x,6); rl=6; break; }
      case 0x21: { uint8_t x[] = {0x41,0x21,0x00,0x00}; memcpy(r,x,4); rl=4; break; }
      default: return; // PID nesuportat: tacere, ca un ECU real
    }
    raspunsScurt(r, rl);
  } else if (mode == 0x03) {
    uint8_t r[] = {0x43, 0x00}; raspunsScurt(r, 2);       // fara DTC
  } else if (mode == 0x04) {
    uint8_t r[] = {0x44}; raspunsScurt(r, 1);
  } else if (mode == 0x09 && pid == 0x00) {
    uint8_t r[] = {0x49, 0x00, 0x40, 0x00, 0x00, 0x00}; raspunsScurt(r, 6);
  } else if (mode == 0x09 && pid == 0x02) {
    pornesteVin();
  } else if (mode == 0x3E) {
    uint8_t r[] = {0x7E, pid}; raspunsScurt(r, 2);        // Tester Present
  } else if (mode == 0x10) {
    uint8_t r[] = {0x50, pid, 0x00, 0x32, 0x01, 0xF4}; raspunsScurt(r, 6);
  } else {
    uint8_t r[] = {0x7F, mode, 0x11}; raspunsScurt(r, 3); // serviciu nesuportat
  }
}

void setup() {
  Serial.begin(115200);
  while (CAN.begin(MCP_ANY, CAN_500KBPS, MCP_16MHZ) != CAN_OK) {
    Serial.println("MCP2515 nu raspunde - verifica CS/cablaj");
    delay(500);
  }
  CAN.setMode(MCP_NORMAL);
  Serial.println("Simulator ECU pornit: 7E8, 500 kbps");
}

void loop() {
  if (CAN.checkReceive() == CAN_MSGAVAIL) {
    long unsigned int id;
    uint8_t len = 0;
    uint8_t buf[8];
    CAN.readMsgBuf(&id, &len, buf);
    if (id == 0x7DF || id == 0x7E0) {
      Serial.print("Cerere ");
      Serial.print(id, HEX);
      Serial.print(": ");
      for (int i = 0; i < len; i++) { Serial.print(buf[i], HEX); Serial.print(" "); }
      Serial.println();
      procesare(buf, len);
    }
  }
}
