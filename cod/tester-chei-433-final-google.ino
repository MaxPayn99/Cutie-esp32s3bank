#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define PIN_DATA 4
#define PIN_LED 13
#define PRAG_PORNIRE 160  // Prag la care pornește detecția
#define PRAG_OPRIRE  90   // Histerezis: nu se oprește imediat la mici pauze între pachete

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oledOk = false;

volatile unsigned long totalMuchii = 0;
volatile unsigned long ultimTimpUs = 0;
volatile unsigned long minPulsUs = 9999;

void IRAM_ATTR ISR_UNIVERSAL() {
  unsigned long acum = micros();
  unsigned long dt = acum - ultimTimpUs;
  ultimTimpUs = acum;
  totalMuchii++;

  // Reține cel mai scurt impuls valid (între 120us și 1500us) pentru calculul vitezei cheii
  if (dt >= 120 && dt <= 1500 && dt < minPulsUs) {
    minPulsUs = dt;
  }
}

void deseneazaAntena(int x, int y, bool emite, uint16_t culoare) {
  oled.drawLine(x + 4, y + 8, x + 4, y + 2, culoare);
  oled.drawLine(x + 2, y + 2, x + 6, y + 2, culoare);
  oled.drawLine(x + 2, y + 2, x + 4, y + 5, culoare);
  oled.drawLine(x + 6, y + 2, x + 4, y + 5, culoare);
  if (emite) {
    oled.drawPixel(x, y + 1, culoare);
    oled.drawPixel(x, y + 3, culoare);
    oled.drawPixel(x + 8, y + 1, culoare);
    oled.drawPixel(x + 8, y + 3, culoare);
  }
}

void setup() {
  pinMode(PIN_DATA, INPUT);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.begin(115200);
  Wire.begin(21, 22);
  Wire.setClock(400000);
  for (uint8_t a = 0x3C; a <= 0x3D && !oledOk; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      oledOk = oled.begin(SSD1306_SWITCHCAPVCC, a);
    }
  }
  attachInterrupt(digitalPinToInterrupt(PIN_DATA), ISR_UNIVERSAL, CHANGE);
  delay(500);
  totalMuchii = 0;
}

void loop() {
  static unsigned long t0 = millis();
  static unsigned int putereSemnal = 0;
  static unsigned long rataCurenta = 0;
  static unsigned long rataStabila = 0;
  static float vitezaKbps = 0.0;
  static unsigned long timpUltimSemnal = 0;
  static int faza = 0;

  if (millis() - t0 >= 100) {
    noInterrupts();
    unsigned long muchii = totalMuchii;
    unsigned long puls = minPulsUs;
    totalMuchii = 0;
    minPulsUs = 9999;
    interrupts();

    rataCurenta = muchii * 10;

    // Prag adaptiv cu histerezis (pornește la 160Hz, menține stabil până sub 90Hz)
    unsigned long pragActiv = (putereSemnal > 0) ? PRAG_OPRIRE : PRAG_PORNIRE;

    if (rataCurenta > pragActiv) {
      // Stabilizare Peak-Hold: păstrează vârful stabil și scade lin doar dacă semnalul slăbește
      if (rataCurenta > rataStabila) {
        rataStabila = rataCurenta;
      } else {
        rataStabila = (rataStabila * 3 + rataCurenta) / 4;
      }

      if (puls < 2000 && puls > 0) {
        float kbpsNou = 1000.0 / (float)puls;
        vitezaKbps = (vitezaKbps == 0.0) ? kbpsNou : (vitezaKbps * 0.7 + kbpsNou * 0.3);
      }

      putereSemnal = constrain(map(rataStabila, PRAG_OPRIRE, 1200, 1, 5), 1, 5);
      timpUltimSemnal = millis();
    } else if (millis() - timpUltimSemnal > 900) {
      putereSemnal = 0;
      rataStabila = 0;
      vitezaKbps = 0.0;
    }
    t0 = millis();
  }

  bool activ = (putereSemnal > 0);
  digitalWrite(PIN_LED, activ ? HIGH : LOW);

  if (!oledOk) return;

  oled.clearDisplay();
  oled.setTextSize(1);

  if (activ) {
    oled.fillRect(14, 6, 112, 12, SSD1306_WHITE);
    deseneazaAntena(17, 7, (millis() / 100) % 2 == 0, SSD1306_BLACK);
    oled.setTextColor(SSD1306_BLACK);
    oled.setCursor(30, 8);
    oled.print("SEMNAL CHEIE!");
  } else {
    oled.drawRect(14, 6, 112, 12, SSD1306_WHITE);
    deseneazaAntena(17, 7, false, SSD1306_WHITE);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(30, 8);
    oled.print("AUTO RF SCANNER");
  }

  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(18, 22);
  if (activ) {
    oled.print(rataStabila);
    oled.print("Hz");
    if (vitezaKbps > 0.2) {
      oled.setCursor(68, 22);
      oled.print(vitezaKbps, 1);
      oled.print("kbps");
    }
  } else {
    oled.print("433.9MHz");
    oled.setCursor(74, 22);
    oled.print("LINISTE");
  }

  int yMijloc = 43;

  if (activ) {
    int amplitudine = map(putereSemnal, 1, 5, 7, 11);
    faza++;
    int prevY = yMijloc;
    for (int x = 16; x <= 125; x++) {
      float distCentru = abs(x - 72) / 54.0;
      float anvelopa = max(0.0f, 1.0f - (distCentru * distCentru));
      float unda = sin((x - 72) * 0.45) * cos(faza * 1.4);
      int y = yMijloc - (int)(unda * amplitudine * anvelopa);
      if (x > 16) {
        oled.drawLine(x - 1, prevY, x, y, SSD1306_WHITE);
        oled.drawLine(x - 1, prevY + 1, x, y + 1, SSD1306_WHITE);
      }
      prevY = y;
    }
  } else {
    oled.drawFastHLine(16, yMijloc, 110, SSD1306_WHITE);
    oled.drawFastHLine(16, yMijloc + 1, 110, SSD1306_WHITE);
  }

  for (int b = 0; b < 5; b++) {
    int h = (b + 1) * 2;
    int bx = 100 + (b * 5);
    int by = 63 - h;
    if (b < (int)putereSemnal) oled.fillRect(bx, by, 3, h, SSD1306_WHITE);
    else oled.drawRect(bx, by, 3, h, SSD1306_WHITE);
  }

  oled.display();
  delay(35);
}
