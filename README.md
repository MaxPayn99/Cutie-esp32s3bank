# Cutie ESP32-S3 de banc — Adrian

Depozit privat de lucru: codul cutiei de test pe banc (ceasuri/ECU), simulator și testerul de chei 433. Fiecare fișier are starea lui reală mai jos — nimic nu e prezentat ca verificat dacă nu a fost testat pe banc.

## Cod

- `cod/esp32-elm327-wifi-logan-v3.ino` — emulator ELM327 WiFi pe ESP32. **Testat pe banc 2026-12-18** (Car Scanner → ESP32 → simulator Arduino, ISO 15765-4 CAN 11-bit 500 kbaud). Testul pe Loganul real nu a fost raportat. Depășit ca direcție de cutia ESP32-S3, păstrat ca bază dovedită.
- `cod/bench-pro-can-v6-1-savvycan.ino` — cutia veche Arduino, 5 moduri (Ascultare, Ping ECU, Simulator ECU, PC SavvyCAN, PC ELM327). **Recepția SavvyCAN dovedită 2026-12-20** pe EDC16C39. Transmisia spre ECU nu a primit răspuns.
- `cod/bench-pro-can-v6-2-savvycan-tx.ino` — variantă cu transmisie prin biblioteca CAN. **Nu a rezolvat** lipsa răspunsului ECU; defectul TX al cutiei vechi rămâne deschis și se retestează de la început în cutia nouă, cu cererea cunoscută `0x7E0 02 1A 40` → `0x7E8 04 5A 40 58 58`.
- `cod/arduino-ecu-simulator-banc-v2.ino` — simulator ECU Arduino. Încărcarea/testarea v2 nu a fost confirmată.
- `cod/tester-chei-433-auto-rf-scanner-led.ino` — AUTO RF SCANNER + LED GPIO13 prin 220 Ω, confirmat „Perfect merge” pe 2026-12-22 dimineața.
- `cod/tester-chei-433-final-google.ino` — **codul final rulat acum pe tester**, varianta Google AI din 2026-12-22 după-amiază, trimisă de Adrian și salvată aici pe 2026-12-23. Praguri: pornire 160 Hz, oprire 90 Hz (histerezis), LED GPIO13, DATA GPIO4, OLED SDA 21/SCL 22. Adrian a confirmat că merge bine și îi place; testerul se lasă așa, fără modificări. Testul afară fără cheie pe baterie rămâne de făcut.

## Scheme verificate

- `scheme-verificate/schema-db25-sonde-corectata-oglinda.png` — DB25 principală pentru sonde, vedere din partea de lipire, pinul 1 dreapta-sus. Decizie 2026-12-22 seara.
- `scheme-verificate/schema-db15-satelit-corectata-oglinda.png` — DB15 pentru satelit, aceeași vedere.

Schemele vechi `*-finala` (desenate ca din față, oglindite) sunt **excluse intenționat** — nu se lipește după ele.

## Reguli de lucru

- Codurile descărcate de pe GitHub se verifică înainte de folosire: licență, întreținere, pinout, test pe banc. Publicat nu înseamnă verificat.
- Hardware-ul cutiei se face complet din prima, fără redeschidere pentru un jumper/rezistență uitată; codul se reîncarcă de câte ori e nevoie.
- Înainte de lipire: lista completă de piese pe masă și verificare pin cu pin.
