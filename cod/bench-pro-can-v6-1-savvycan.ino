#include <LiquidCrystal.h>
#include <SPI.h>
#include <CAN.h>
#include <EEPROM.h>

LiquidCrystal lcd(8, 9, 4, 5, 6, 7);

// Pini Encoder Rotativ
const int pinCLK = A1;
const int pinDT  = A2;
const int pinSW  = A3;

// Pin CS al modulului HW-184
const int pinCS = 3;

// 0 = ASCULTARE, 1 = PING ECU, 2 = SIMULATOR ECU COMPLET, 3 = PC SAVVYCAN, 4 = PC ELM327
int modLucru = 0;

int rpm = 800;
int ultimaStareCLK;
unsigned long ultimulClick = 0;

unsigned long numarPachete = 0;
long ultimulID = 0;

char pcBuf[40];
uint8_t pcIdx = 0;
bool pcConectat = false;

bool elmEcho = true;
bool elmSpaces = true;
bool elmHeaders = false;

void scrieRegistruMCP(uint8_t adresa, uint8_t valoare) {
  digitalWrite(pinCS, LOW);
  SPI.transfer(0x02);
  SPI.transfer(adresa);
  SPI.transfer(valoare);
  digitalWrite(pinCS, HIGH);
}

uint8_t citesteRegistruMCP(uint8_t adresa) {
  digitalWrite(pinCS, LOW);
  SPI.transfer(0x03);
  SPI.transfer(adresa);
  uint8_t val = SPI.transfer(0x00);
  digitalWrite(pinCS, HIGH);
  return val;
}

void trimiteCANRapid(uint32_t id, uint8_t* date, uint8_t len = 8, bool extins = false) {
  scrieRegistruMCP(0x30, 0x00);

  if (!extins) {
    scrieRegistruMCP(0x31, (id >> 3) & 0xFF);
    scrieRegistruMCP(0x32, (id & 0x07) << 5);
  } else {
    scrieRegistruMCP(0x31, (id >> 21) & 0xFF);
    scrieRegistruMCP(0x32, (((id >> 18) & 0x07) << 5) | 0x08 | ((id >> 16) & 0x03));
    scrieRegistruMCP(0x33, (id >> 8) & 0xFF);
    scrieRegistruMCP(0x34, id & 0xFF);
  }

  if (len > 8) len = 8;
  scrieRegistruMCP(0x35, len);

  for (uint8_t i = 0; i < len; i++) {
    scrieRegistruMCP(0x36 + i, *(date + i));
  }

  scrieRegistruMCP(0x30, 0x08);

  unsigned long start = micros();
  while ((citesteRegistruMCP(0x30) & 0x08) && (micros() - start < 2000));
}

void trimiteCAN8(uint32_t id, uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7) {
  uint8_t buf[8];
  buf[0] = b0; buf[1] = b1; buf[2] = b2; buf[3] = b3;
  buf[4] = b4; buf[5] = b5; buf[6] = b6; buf[7] = b7;
  trimiteCANRapid(id, buf, 8, false);
}

void seteazaModCAN() {
  numarPachete = 0;
  ultimulID = 0;
  pcConectat = (modLucru == 3);
  EEPROM.update(0, modLucru);
  pcIdx = 0;

  Serial.end();
  if (modLucru == 4) Serial.begin(38400);
  else Serial.begin(115200);

  CAN.begin(500E3);

  if (modLucru == 0) {
    scrieRegistruMCP(0x30, 0x00);
    scrieRegistruMCP(0x0F, 0x60);
  } else {
    scrieRegistruMCP(0x0F, 0x00);
  }
}

uint8_t hexToByte(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return 0;
}

void proceseazaComandaSLCAN() {
  char cmd = pcBuf[0];
  switch (cmd) {
    case 'V': Serial.print(F("V1013\r")); break;
    case 'N': Serial.print(F("NA001\r")); break;
    case 'S':
      if (pcBuf[1] == '4') CAN.begin(125E3);
      else if (pcBuf[1] == '5') CAN.begin(250E3);
      else if (pcBuf[1] == '6') CAN.begin(500E3);
      else if (pcBuf[1] == '8') CAN.begin(1000E3);
      Serial.print('\r');
      break;
    case 'O': scrieRegistruMCP(0x0F, 0x00); pcConectat = true; Serial.print('\r'); break;
    case 'L': scrieRegistruMCP(0x0F, 0x60); pcConectat = true; Serial.print('\r'); break;
    case 'C': scrieRegistruMCP(0x0F, 0x60); pcConectat = false; Serial.print('\r'); break;
    case 't': {
      if (pcIdx >= 5) {
        uint16_t id = (hexToByte(pcBuf[1]) << 8) | (hexToByte(pcBuf[2]) << 4) | hexToByte(pcBuf[3]);
        uint8_t len = hexToByte(pcBuf[4]);
        uint8_t data[8];
        memset(data, 0, 8);
        for (uint8_t i = 0; i < len && i < 8; i++) {
          *(data + i) = (hexToByte(pcBuf[5 + i * 2]) << 4) | hexToByte(pcBuf[6 + i * 2]);
        }
        trimiteCANRapid(id, data, len, false);
        numarPachete++;
      }
      Serial.print('\r');
      break;
    }
    default: Serial.print('\r'); break;
  }
}

void proceseazaComandaELM() {
  char clean[32];
  uint8_t len = 0;
  for (uint8_t i = 0; i < pcIdx && len < 31; i++) {
    char c = *(pcBuf + i);
    if (c != ' ') {
      if (c >= 'a' && c <= 'z') c -= 32;
      *(clean + len) = c;
      len++;
    }
  }
  *(clean + len) = '\0';
  if (len == 0) { Serial.print(F("\r>")); return; }
  if (elmEcho) { Serial.print(pcBuf); Serial.print('\r'); }
  pcConectat = true;

  if (clean[0] == 'A' && clean[1] == 'T') {
    if (strcmp(clean, "ATZ") == 0) { elmEcho = true; elmSpaces = true; elmHeaders = false; Serial.print(F("\rELM327 v1.5\r\r>")); }
    else if (strcmp(clean, "ATE0") == 0) { elmEcho = false; Serial.print(F("OK\r\r>")); }
    else if (strcmp(clean, "ATS0") == 0) { elmSpaces = false; Serial.print(F("OK\r\r>")); }
    else if (strcmp(clean, "ATH0") == 0) { elmHeaders = false; Serial.print(F("OK\r\r>")); }
    else if (strcmp(clean, "ATH1") == 0) { elmHeaders = true; Serial.print(F("OK\r\r>")); }
    else if (strcmp(clean, "ATRV") == 0) { Serial.print(F("12.4V\r\r>")); }
    else { Serial.print(F("OK\r\r>")); }
    return;
  }
  Serial.print(F("NO DATA\r\r>"));
}

void setup() {
  Serial.begin(115200);
  lcd.begin(16, 2);
  lcd.print(F("BENCH PRO CAN v6.1"));
  lcd.setCursor(0, 1);
  lcd.print(F("Init MCP2515..."));

  pinMode(pinCLK, INPUT_PULLUP);
  pinMode(pinDT, INPUT_PULLUP);
  pinMode(pinSW, INPUT_PULLUP);
  ultimaStareCLK = digitalRead(pinCLK);

  CAN.setPins(pinCS, 2);
  CAN.setClockFrequency(8E6);

  uint8_t modSalvat = EEPROM.read(0);
  if (modSalvat <= 4) modLucru = modSalvat;

  if (CAN.begin(500E3)) {
    seteazaModCAN();
    lcd.setCursor(0, 1);
    lcd.print(F("CAN OK (500kbps)"));
  } else {
    lcd.setCursor(0, 1);
    lcd.print(F("Eroare MCP2515! "));
    while (1);
  }
  delay(1000);
  lcd.clear();
}

void citesteEncoder() {
  int stareCurentaCLK = digitalRead(pinCLK);
  if (stareCurentaCLK != ultimaStareCLK && stareCurentaCLK == 1) {
    if (modLucru == 2) {
      if (digitalRead(pinDT) != stareCurentaCLK) rpm -= 100;
      else rpm += 100;
      if (rpm > 7000) rpm = 7000;
      if (rpm < 0) rpm = 0;
    }
  }
  ultimaStareCLK = stareCurentaCLK;

  if (digitalRead(pinSW) == LOW && millis() - ultimulClick > 350) {
    modLucru++;
    if (modLucru > 4) modLucru = 0;
    seteazaModCAN();
    lcd.clear();
    ultimulClick = millis();
  }
}

void loop() {
  citesteEncoder();

  if (modLucru == 3 || modLucru == 4) {
    while (Serial.available()) {
      char c = Serial.read();
      if (c == '\r' || c == '\n') {
        if (pcIdx > 0) {
          *(pcBuf + pcIdx) = '\0';
          if (modLucru == 3) proceseazaComandaSLCAN();
          else proceseazaComandaELM();
          pcIdx = 0;
        }
      } else if (pcIdx < 38) {
        *(pcBuf + pcIdx) = c;
        pcIdx++;
      }
    }
    if (modLucru == 3) {
      int packetSize = CAN.parsePacket();
      if (packetSize && pcConectat) {
        long id = CAN.packetId();
        numarPachete++;
        Serial.print('t');
        char idStr[4]; sprintf(idStr, "%03X", (uint16_t)id); Serial.print(idStr);
        Serial.print(packetSize, HEX);
        while (CAN.available()) {
          uint8_t b = CAN.read();
          if (b < 0x10) Serial.print('0');
          Serial.print(b, HEX);
        }
        Serial.print('\r');
      }
    }
    static unsigned long ultimulLCD = 0;
    if (millis() - ultimulLCD > 400) {
      lcd.setCursor(0, 0);
      if (modLucru == 3) lcd.print(F("MOD: PC SAVVYCAN"));
      else lcd.print(F("MOD: PC ELM327  "));
      lcd.setCursor(0, 1);
      if (pcConectat) { lcd.print(F("ACTIV P:")); lcd.print(numarPachete); lcd.print(F("      ")); }
      else lcd.print(F("Astept PC...    "));
      ultimulLCD = millis();
    }
    return;
  }

  if (modLucru == 0 || modLucru == 1) {
    int packetSize = CAN.parsePacket();
    if (packetSize) {
      ultimulID = CAN.packetId();
      numarPachete++;
      while (CAN.available()) CAN.read();
    }
  }

  if (modLucru == 0) {
    lcd.setCursor(0, 0); lcd.print(F("MOD: ASCULTARE  "));
    lcd.setCursor(0, 1);
    if (numarPachete == 0) lcd.print(F("Astept trafic..."));
    else { lcd.print(F("ID:")); lcd.print(ultimulID, HEX); lcd.print(F(" P:")); lcd.print(numarPachete); lcd.print(F("   ")); }
  }
  else if (modLucru == 1) {
    static unsigned long ultimulPing = 0;
    if (millis() - ultimulPing >= 500) {
      trimiteCAN8(0x7DF, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
      trimiteCAN8(0x7E0, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
      ultimulPing = millis();
    }
    lcd.setCursor(0, 0); lcd.print(F("MOD: PING ECU   "));
    lcd.setCursor(0, 1);
    if (numarPachete == 0) lcd.print(F("Interoghez ECU.."));
    else { lcd.print(F("OK! ID:")); lcd.print(ultimulID, HEX); lcd.print(F(" #")); lcd.print(numarPachete); lcd.print(F("  ")); }
  }
  else if (modLucru == 2) {
    int packetSize = CAN.parsePacket();
    if (packetSize) {
      long reqId = CAN.packetId();
      uint8_t r0 = CAN.available() ? CAN.read() : 0;
      uint8_t r1 = CAN.available() ? CAN.read() : 0;
      uint8_t r2 = CAN.available() ? CAN.read() : 0;
      while (CAN.available()) CAN.read();

      if (reqId == 0x7DF || reqId == 0x7E0) {
        numarPachete++;
        uint8_t frameType = (r0 >> 4) & 0x0F;

        if (frameType == 3) {
          trimiteCAN8(0x7E8, 0x21, 'U', 'U', '1', '5', 'S', 'D', 'A');
          delay(2);
          trimiteCAN8(0x7E8, 0x22, '1', '5', '2', '3', '4', '5', '6');
        }
        else if (r1 == 0x01) {
          if (r2 == 0x00) {
            trimiteCAN8(0x7E8, 0x06, 0x41, 0x00, 0x98, 0x3B, 0x80, 0x11, 0x00);
          } else if (r2 == 0x20) {
            trimiteCAN8(0x7E8, 0x06, 0x41, 0x20, 0x80, 0x00, 0x00, 0x01, 0x00);
          } else if (r2 == 0x40) {
            trimiteCAN8(0x7E8, 0x06, 0x41, 0x40, 0x40, 0x00, 0x00, 0x00, 0x00);
          } else if (r2 == 0x04) {
            trimiteCAN8(0x7E8, 0x03, 0x41, 0x04, 0x59, 0x00, 0x00, 0x00, 0x00);
          } else if (r2 == 0x05) {
            trimiteCAN8(0x7E8, 0x03, 0x41, 0x05, 0x82, 0x00, 0x00, 0x00, 0x00);
          } else if (r2 == 0x0C) {
            uint16_t obdRpm = rpm * 4;
            trimiteCAN8(0x7E8, 0x04, 0x41, 0x0C, (obdRpm >> 8) & 0xFF, obdRpm & 0xFF, 0x00, 0x00, 0x00);
          } else if (r2 == 0x0D) {
            trimiteCAN8(0x7E8, 0x03, 0x41, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x00);
          } else if (r2 == 0x0F) {
            trimiteCAN8(0x7E8, 0x03, 0x41, 0x0F, 0x3C, 0x00, 0x00, 0x00, 0x00);
          } else if (r2 == 0x11) {
            trimiteCAN8(0x7E8, 0x03, 0x41, 0x11, 0x1A, 0x00, 0x00, 0x00, 0x00);
          } else if (r2 == 0x1C) {
            trimiteCAN8(0x7E8, 0x03, 0x41, 0x1C, 0x01, 0x00, 0x00, 0x00, 0x00);
          } else {
            trimiteCAN8(0x7E8, 0x03, 0x7F, 0x01, 0x12, 0x00, 0x00, 0x00, 0x00);
          }
        }
        else if (r1 == 0x03) {
          trimiteCAN8(0x7E8, 0x02, 0x43, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
        }
        else if (r1 == 0x04) {
          trimiteCAN8(0x7E8, 0x01, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
        }
        else if (r1 == 0x09 && r2 == 0x02) {
          trimiteCAN8(0x7E8, 0x10, 0x14, 0x49, 0x02, 0x01, 'U', 'U', '1');
        }
        else if (r1 == 0x3E) {
          trimiteCAN8(0x7E8, 0x02, 0x7E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
        }
        else {
          trimiteCAN8(0x7E8, 0x03, 0x7F, r1, 0x11, 0x00, 0x00, 0x00, 0x00);
        }
      }
    }
    lcd.setCursor(0, 0); lcd.print(F("MOD: SIMULATOR  "));
    lcd.setCursor(0, 1);
    lcd.print(F("RPM:")); lcd.print(rpm); lcd.print(F(" P:")); lcd.print(numarPachete); lcd.print(F("   "));
  }
}
