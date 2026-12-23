// Tester chei 433 - AUTO RF SCANNER (codul care merge in atelier) + LED extern
// Singura modificare fata de codul incarcat de Adrian: LED pe GPIO13
// prin rezistenta 220 ohm, catod la GND. Aprins exact cand scrie SEMNAL CHEIE.
// Pragurile si afisarea sunt neschimbate. LED-ul se comanda INAINTE de
// verificarea OLED-ului (if (!oledOk) return), altfel cu OLED deconectat
// LED-ul nu se aprinde. Versiune confirmata de Adrian 2026-12-22: "Perfect merge".

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define PIN_DATA 4
#define PIN_LED 13  // LED extern prin 220 ohm la GPIO13, catod la GND
#define PRAG_LOGAN_JOS 140  // Prag jos pentru Logan (sub 140Hz)
#define PRAG_IMPULSURI 26   // Prag ridicat pentru Jumper/VW (ignoră interferențele OLED din carcasă)

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oledOk = false;

volatile unsigned long ultimulTimpUs = 0;
volatile unsigned int impulsuriValide = 0;
volatile unsigned long totalMuchii = 0;
volatile unsigned int ultimaLatimeUs = 0;

void IRAM_ATTR ISR_UNIVERSAL() {
  unsigned long acum = micros();
  unsigned long durata = acum - ultimulTimpUs;
  ultimulTimpUs = acum;
  totalMuchii++;

  // Restrângem fereastra la impulsuri tipice de telecomandă (100us - 850us)
  // Interferențele OLED din carcasă sunt de obicei > 900us (cum se vedea 983us/1030us în poză)
  if (durata >= 100 && durata <= 850) {
    impulsuriValide++;
    ultimaLatimeUs = durata;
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
}

void loop() {
  static unsigned long t0 = millis();
  static unsigned int putereSemnal = 0;
  static unsigned int pulsCurent = 0;
  static unsigned long rataHz = 500;
  static unsigned long timpUltimSemnal = 0;
  static uint8_t confirmariLogan = 0;
  static int faza = 0;

  if (millis() - t0 >= 50) {
    noInterrupts();
    unsigned int valide = impulsuriValide;
    unsigned long muchii = totalMuchii;
    unsigned int latime = ultimaLatimeUs;
    impulsuriValide = 0;
    totalMuchii = 0;
    interrupts();

    rataHz = muchii * 20;

    // MODUL 1: Chei cu impulsuri rapide (Jumper, VW, Opel, BMW)
    bool detectatImpuls = (valide >= PRAG_IMPULSURI);

    // MODUL 2: Chei cu preambul lung (Logan, Dacia, Renault) - cere 2 citiri consecutive sub 140Hz
    if (rataHz < PRAG_LOGAN_JOS) {
      if (confirmariLogan < 5) confirmariLogan++;
    } else {
      confirmariLogan = 0;
    }
    bool detectatLogan = (confirmariLogan >= 2);

    if (detectatImpuls || detectatLogan) {
      if (detectatImpuls) {
        putereSemnal = constrain(map(valide, PRAG_IMPULSURI, 70, 1, 5), 1, 5);
        pulsCurent = latime;
      } else {
        putereSemnal = constrain(map(rataHz, PRAG_LOGAN_JOS, 10, 2, 5), 2, 5);
        pulsCurent = 0;
      }
      timpUltimSemnal = millis();
    } else if (millis() - timpUltimSemnal > 250) {
      putereSemnal = 0;
    }

    t0 = millis();
  }

  bool activ = (putereSemnal > 0);
  digitalWrite(PIN_LED, activ ? HIGH : LOW);

  if (!oledOk) return;

  oled.clearDisplay();
  oled.setTextSize(1);

  // ================= BARA DE SUS =================
  if (activ) {
    oled.fillRect(2, 0, 124, 12, SSD1306_WHITE);
    deseneazaAntena(5, 1, (millis() / 100) % 2 == 0, SSD1306_BLACK);
    oled.setTextColor(SSD1306_BLACK);
    oled.setCursor(18, 2);
    oled.print("SEMNAL CHEIE!");
  } else {
    oled.drawRect(2, 0, 124, 12, SSD1306_WHITE);
    deseneazaAntena(5, 1, false, SSD1306_WHITE);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(18, 2);
    oled.print("AUTO RF SCANNER");
  }

  // ================= TELEMETRIE + VU-METRU =================
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(4, 15);
  if (activ && pulsCurent > 0) {
    oled.print(pulsCurent);
    oled.print("us");
  } else {
    oled.print(rataHz);
    oled.print("Hz");
  }

  oled.setCursor(52, 15);
  oled.print(activ ? "DETECTAT" : "LINISTE ");

  for (int b = 0; b < 5; b++) {
    int h = (b + 1) * 2;
    int bx = 100 + (b * 5);
    int by = 23 - h;
    if (b < (int)putereSemnal) oled.fillRect(bx, by, 3, h, SSD1306_WHITE);
    else oled.drawRect(bx, by, 3, h, SSD1306_WHITE);
  }

  // ================= LINIA DIN MIJLOC =================
  int yMijloc = 45;

  if (activ) {
    int amplitudine = map(putereSemnal, 1, 5, 10, 17);
    faza++;
    int prevY = yMijloc;

    for (int x = 4; x <= 123; x++) {
      float distCentru = abs(x - 64) / 60.0;
      float anvelopa = max(0.0f, 1.0f - (distCentru * distCentru));
      float unda = sin((x - 64) * 0.45) * cos(faza * 1.4);
      int y = yMijloc - (int)(unda * amplitudine * anvelopa);

      if (x > 4) {
        oled.drawLine(x - 1, prevY, x, y, SSD1306_WHITE);
        oled.drawLine(x - 1, prevY + 1, x, y + 1, SSD1306_WHITE);
      }
      prevY = y;
    }
  } else {
    oled.drawFastHLine(4, yMijloc, 120, SSD1306_WHITE);
    oled.drawFastHLine(4, yMijloc + 1, 120, SSD1306_WHITE);
  }

  oled.display();
  delay(35);
}
