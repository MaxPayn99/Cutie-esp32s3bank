// ESP32 ELM327 WiFi emulator - v3
// Fixuri fata de v1: hex cu majuscule, raspuns imediat dupa cadru (nu mai asteapta
// 300ms la fiecare cerere), memset pe structurile TWAI, ATCRA/ATST/ATL/ATAT,
// multi-frame ISO-TP taiat la lungimea reala.
#include <WiFi.h>
#include "driver/twai.h"

#define CAN_TX_PIN GPIO_NUM_5
#define CAN_RX_PIN GPIO_NUM_4

IPAddress local_IP(192, 168, 0, 10);
IPAddress gateway(192, 168, 0, 10);
IPAddress subnet(255, 255, 255, 0);

WiFiServer server(35000);
WiFiClient client;

String wifiCmd = "";
bool elmEcho = true;
bool elmSpaces = true;
bool elmHeaders = false;
bool elmExt29 = false;
bool driverInstalled = false;
uint32_t customHeader = 0x7DF;
int32_t rxFilter = -1;          // ATCRA
int elmProtocol = 6;            // 6=11/500 7=29/500 8=11/250 9=29/250
unsigned long elmTimeoutMs = 300;

void initCAN(long baud, bool extins) {
  if (driverInstalled) {
    twai_stop();
    twai_driver_uninstall();
    driverInstalled = false;
  }
  twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
  g_config.tx_queue_len = 10;
  g_config.rx_queue_len = 30;

  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
  if (baud == 250000) t_config = TWAI_TIMING_CONFIG_250KBITS();
  else if (baud == 125000) t_config = TWAI_TIMING_CONFIG_125KBITS();

  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK) {
    driverInstalled = true;
    twai_start();
    elmExt29 = extins;
    customHeader = extins ? 0x18DB33F1 : 0x7DF;
    rxFilter = -1;
  }
}

void verificaSiRecupereazaCAN() {
  if (!driverInstalled) return;
  twai_status_info_t status;
  if (twai_get_status_info(&status) == ESP_OK) {
    if (status.state == TWAI_STATE_BUS_OFF) {
      twai_initiate_recovery();
    } else if (status.state == TWAI_STATE_STOPPED) {
      twai_start();
    }
  }
}

int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

void trimiteFlowControl(uint32_t rxId, bool ext) {
  twai_message_t fc;
  memset(&fc, 0, sizeof(fc));
  if (!ext && rxId >= 0x7E8 && rxId <= 0x7EF) fc.identifier = rxId - 8;
  else if (!ext) fc.identifier = customHeader;
  else fc.identifier = 0x18DA00F1 | ((rxId >> 8) & 0xFF);
  fc.extd = ext ? 1 : 0;
  fc.data_length_code = 8;
  fc.data[0] = 0x30;
  fc.data[1] = 0x00;
  fc.data[2] = 0x00;
  twai_transmit(&fc, pdMS_TO_TICKS(10));
}

void printHexByte(uint8_t b) {
  char buf[3];
  snprintf(buf, sizeof(buf), "%02X", b);
  client.print(buf);
}

void printHeader(uint32_t id, bool ext) {
  char buf[10];
  if (ext) snprintf(buf, sizeof(buf), "%08X", (unsigned)id);
  else snprintf(buf, sizeof(buf), "%03X", (unsigned)id);
  client.print(buf);
  if (elmSpaces) client.print(" ");
}

void okPrompt() { client.print("OK\r\r>"); }

void proceseazaELM(String raw) {
  if (!client || !client.connected()) return;
  Serial.println("CMD: " + raw);
  if (elmEcho) client.print(raw + "\r");

  raw.replace(" ", "");
  raw.toUpperCase();
  if (raw.length() == 0) { client.print("\r>"); return; }

  if (raw.startsWith("AT")) {
    if (raw == "ATZ" || raw == "ATWS") {
      elmEcho = true; elmSpaces = true; elmHeaders = false;
      elmProtocol = 6; elmTimeoutMs = 300;
      initCAN(500000, false);
      client.print("\rELM327 v1.5\r\r>");
    } else if (raw == "ATD") {
      elmEcho = true; elmSpaces = true; elmHeaders = false;
      initCAN(500000, false);
      okPrompt();
    } else if (raw == "ATCS") {
      twai_status_info_t st;
      twai_get_status_info(&st);
      client.print("STATE:" + String(st.state) + " TX_ERR:" + String(st.tx_error_counter) +
                   " RX_ERR:" + String(st.rx_error_counter) + "\r\r>");
    } else if (raw == "ATI" || raw == "AT@1") {
      client.print("ELM327 v1.5\r\r>");
    } else if (raw == "ATE0") { elmEcho = false; okPrompt();
    } else if (raw == "ATE1") { elmEcho = true; okPrompt();
    } else if (raw == "ATS0") { elmSpaces = false; okPrompt();
    } else if (raw == "ATS1") { elmSpaces = true; okPrompt();
    } else if (raw == "ATH0") { elmHeaders = false; okPrompt();
    } else if (raw == "ATH1") { elmHeaders = true; okPrompt();
    } else if (raw == "ATRV") {
      client.print("12.6V\r\r>");   // TODO: masurare reala pe ADC cu divizor
    } else if (raw == "ATIGN") {
      client.print("ON\r\r>");
    } else if (raw.startsWith("ATSH")) {
      String hStr = raw.substring(4);
      customHeader = strtoul(hStr.c_str(), NULL, 16);
      elmExt29 = (hStr.length() > 3);
      okPrompt();
    } else if (raw.startsWith("ATCRA")) {
      String hStr = raw.substring(5);
      rxFilter = hStr.length() ? (int32_t)strtoul(hStr.c_str(), NULL, 16) : -1;
      okPrompt();
    } else if (raw.startsWith("ATST")) {
      long v = strtol(raw.substring(4).c_str(), NULL, 16);
      if (v > 0) elmTimeoutMs = v * 4;
      okPrompt();
    } else if (raw.startsWith("ATSP")) {
      char p = raw.charAt(4);
      if (p == '7')      { elmProtocol = 7; initCAN(500000, true); }
      else if (p == '8') { elmProtocol = 8; initCAN(250000, false); }
      else if (p == '9') { elmProtocol = 9; initCAN(250000, true); }
      else               { elmProtocol = 6; initCAN(500000, false); }
      okPrompt();
    } else if (raw == "ATDP") {
      if (elmProtocol == 7) client.print("ISO 15765-4 (CAN 29/500)\r\r>");
      else if (elmProtocol == 8) client.print("ISO 15765-4 (CAN 11/250)\r\r>");
      else if (elmProtocol == 9) client.print("ISO 15765-4 (CAN 29/250)\r\r>");
      else client.print("ISO 15765-4 (CAN 11/500)\r\r>");
    } else if (raw == "ATDPN") {
      client.print(String(elmProtocol) + "\r\r>");
    } else {
      okPrompt();  // ATL, ATAT, ATAL, ATFC..., etc.
    }
    return;
  }

  // Validare hex
  if (raw.length() % 2 != 0) { client.print("?\r\r>"); return; }
  int len = raw.length() / 2;
  uint8_t payload[64];
  if (len == 0 || len > 64) { client.print("?\r\r>"); return; }
  for (int i = 0; i < len; i++) {
    int hi = hexVal(raw.charAt(i * 2));
    int lo = hexVal(raw.charAt(i * 2 + 1));
    if (hi < 0 || lo < 0) { client.print("?\r\r>"); return; }
    payload[i] = (hi << 4) | lo;
  }

  verificaSiRecupereazaCAN();
  twai_message_t dummy;
  while (twai_receive(&dummy, 0) == ESP_OK);

  // Transmisie ISO-TP (single sau multi-frame)
  twai_message_t txMsg;
  memset(&txMsg, 0, sizeof(txMsg));
  txMsg.identifier = customHeader;
  txMsg.extd = elmExt29 ? 1 : 0;
  txMsg.data_length_code = 8;

  if (len <= 7) {
    txMsg.data[0] = len;
    memcpy(&txMsg.data[1], payload, len);
    if (twai_transmit(&txMsg, pdMS_TO_TICKS(20)) != ESP_OK) {
      verificaSiRecupereazaCAN();
      client.print("CAN ERROR\r\r>");
      return;
    }
  } else {
    txMsg.data[0] = 0x10 | ((len >> 8) & 0x0F);
    txMsg.data[1] = len & 0xFF;
    memcpy(&txMsg.data[2], payload, 6);
    if (twai_transmit(&txMsg, pdMS_TO_TICKS(20)) != ESP_OK) {
      client.print("CAN ERROR\r\r>");
      return;
    }
    // Asteapta Flow Control
    bool fcPrimit = false;
    unsigned long t0 = millis();
    while (millis() - t0 < 500) {
      twai_message_t rx;
      if (twai_receive(&rx, pdMS_TO_TICKS(5)) == ESP_OK && (rx.data[0] >> 4) == 3) {
        fcPrimit = true;
        break;
      }
    }
    if (!fcPrimit) { client.print("NO DATA\r\r>"); return; }
    int offset = 6;
    uint8_t seq = 1;
    while (offset < len) {
      memset(&txMsg, 0, sizeof(txMsg));
      txMsg.identifier = customHeader;
      txMsg.extd = elmExt29 ? 1 : 0;
      txMsg.data_length_code = 8;
      txMsg.data[0] = 0x20 | (seq & 0x0F);
      int chunk = min(7, len - offset);
      memcpy(&txMsg.data[1], &payload[offset], chunk);
      twai_transmit(&txMsg, pdMS_TO_TICKS(20));
      offset += chunk;
      seq++;
      delay(2);
    }
  }

  // Receptie
  unsigned long startWait = millis();
  unsigned long lastFrame = 0;
  bool primit = false;
  bool multiFrameActiv = false;
  int multiRamase = 0;

  while (true) {
    unsigned long acum = millis();
    unsigned long deadline = startWait + elmTimeoutMs + (multiFrameActiv ? 1000 : 0);
    if (acum > deadline) break;
    // Raspuns primit: iesim repede, nu asteptam tot timeout-ul.
    // La broadcast (7DF) mai asteptam 40ms pentru alte ECU-uri.
    if (primit && !multiFrameActiv) {
      unsigned long grace = (customHeader == 0x7DF && rxFilter < 0) ? 40 : 5;
      if (acum - lastFrame > grace) break;
    }
    if (multiFrameActiv && multiRamase <= 0) break;

    twai_message_t rxMsg;
    if (twai_receive(&rxMsg, pdMS_TO_TICKS(2)) != ESP_OK) continue;

    uint32_t id = rxMsg.identifier;
    bool esteRaspuns;
    if (rxFilter >= 0) esteRaspuns = ((int32_t)id == rxFilter);
    else esteRaspuns = (!rxMsg.extd && ((id >= 0x7E8 && id <= 0x7EF) || id == (customHeader + 8) || id == (customHeader + 0x20))) ||
                       (rxMsg.extd && ((id & 0xFFFF00) == 0xDAF100));
    if (!esteRaspuns) continue;

    primit = true;
    lastFrame = millis();
    uint8_t frameType = (rxMsg.data[0] >> 4) & 0x0F;

    if (frameType == 0) {
      if (elmHeaders) printHeader(id, rxMsg.extd);
      uint8_t pciLen = rxMsg.data[0] & 0x0F;
      if (pciLen > 7) pciLen = 7;
      for (int i = 1; i <= pciLen; i++) {
        printHexByte(rxMsg.data[i]);
        if (elmSpaces && i < pciLen) client.print(" ");
      }
      client.print("\r");
    } else if (frameType == 1) {
      multiFrameActiv = true;
      trimiteFlowControl(id, rxMsg.extd);
      uint16_t totalBytes = ((rxMsg.data[0] & 0x0F) << 8) | rxMsg.data[1];
      multiRamase = totalBytes - 6;
      char buf[8];
      snprintf(buf, sizeof(buf), "%03X", totalBytes);
      client.print(buf);
      client.print("\r0:");
      if (elmSpaces) client.print(" ");
      for (int i = 2; i < 8; i++) {
        printHexByte(rxMsg.data[i]);
        if (elmSpaces && i < 7) client.print(" ");
      }
      client.print("\r");
    } else if (frameType == 2) {
      uint8_t seq = rxMsg.data[0] & 0x0F;
      char buf[4];
      snprintf(buf, sizeof(buf), "%X:", seq);
      client.print(buf);
      if (elmSpaces) client.print(" ");
      int dePrintat = min(7, multiRamase);
      for (int i = 1; i <= dePrintat; i++) {
        printHexByte(rxMsg.data[i]);
        if (elmSpaces && i < dePrintat) client.print(" ");
      }
      multiRamase -= dePrintat;
      client.print("\r");
    }
  }

  if (!primit) {
    twai_status_info_t st;
    twai_get_status_info(&st);
    if (st.tx_error_counter > 0 || st.state == TWAI_STATE_BUS_OFF) client.print("CAN ERROR\r");
    else client.print("NO DATA\r");
  }
  client.print("\r>");
}

void setup() {
  Serial.begin(115200);
  pinMode(2, OUTPUT);
  digitalWrite(2, HIGH);

  initCAN(500000, false);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(local_IP, gateway, subnet);
  WiFi.softAP("OBD2-WIFI-PRO", "12345678");

  server.begin();
}

void loop() {
  verificaSiRecupereazaCAN();

  WiFiClient newClient = server.available();
  if (newClient) {
    if (client) client.stop();
    client = newClient;
    wifiCmd = "";
    Serial.println("Client nou conectat");
  }

  if (client && client.connected()) {
    while (client.available()) {
      char c = client.read();
      if (c == '\r' || c == '\n') {
        if (wifiCmd.length() > 0) {
          proceseazaELM(wifiCmd);
          wifiCmd = "";
        }
      } else if (wifiCmd.length() < 200) {
        wifiCmd += c;
      }
    }
  }
}
