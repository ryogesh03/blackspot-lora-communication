// ===== Black Spot Communication - RECEIVER (Arduino Uno) =====
// Libraries: LoRa (Sandeep Mistry)
// NOT TESTED ON HARDWARE by the author of this revision - test every step in the checklist.

#include <SPI.h>
#include <LoRa.h>
#include <LiquidCrystal.h>

LiquidCrystal lcd(7, 6, 5, 4, 3, 2);

#define LORA_SS    10
#define LORA_RST   9
#define LORA_DIO0  8

const long LORA_FREQ = 433E6;
const int  LORA_SF   = 12;                 // MUST match the transmitter
const unsigned long SHOW_MS   = 30000;     // how long an alert stays on screen
const unsigned long SCROLL_MS = 450;       // scroll speed of line 2

String header = "", body = "";
unsigned long showUntil = 0, lastScroll = 0;
unsigned int scrollPos = 0;

void showLine(uint8_t row, String text) {
  while (text.length() < 16) text += ' ';
  lcd.setCursor(0, row);
  lcd.print(text.substring(0, 16));
}

void idleScreen() {
  showLine(0, "Black Spot RX");
  showLine(1, "Waiting Data");
}

void handlePacket(const String &msg, int rssi) {
  int bar = msg.indexOf('|');
  String type = (bar < 0) ? msg : msg.substring(0, bar);
  String rest = (bar < 0) ? ""  : msg.substring(bar + 1);
  rest.replace('|', ' ');                  // no special characters on the LCD
  rest.replace('\n', ' ');

  if      (type == "SOS")   header = "!! SOS !!";
  else if (type == "ALERT") header = "ALERT";
  else if (type == "MSG")   header = "MESSAGE";
  else                      header = "DATA";

  showLine(0, header + " " + String(rssi) + "dBm");
  body = rest + "   ";
  scrollPos = 0;
  showUntil = millis() + SHOW_MS;
}

void setup() {
  Serial.begin(9600);

  lcd.begin(16, 2);
  showLine(0, "LoRa RX Start");

  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    showLine(1, "LoRa Failed");
    Serial.println("LoRa init failed");
    while (1);
  }
  LoRa.setSpreadingFactor(LORA_SF);
  LoRa.enableCrc();

  delay(1500);
  idleScreen();
  Serial.println("Waiting for data...");
}

void loop() {
  int size = LoRa.parsePacket();
  if (size) {
    String msg = "";
    while (LoRa.available()) msg += (char)LoRa.read();
    int rssi = LoRa.packetRssi();
    Serial.print("RX: ");
    Serial.print(msg);
    Serial.print("  RSSI=");
    Serial.print(rssi);
    Serial.print(" dBm  SNR=");
    Serial.println(LoRa.packetSnr());
    handlePacket(msg, rssi);
  }

  // scrolling second line, no blocking delay so packets are never missed
  if (showUntil != 0) {
    if (millis() >= showUntil) {
      showUntil = 0;
      idleScreen();
    } else if (millis() - lastScroll >= SCROLL_MS) {
      lastScroll = millis();
      String win = "";
      for (int i = 0; i < 16; i++) win += body.charAt((scrollPos + i) % body.length());
      showLine(1, win);
      scrollPos = (scrollPos + 1) % body.length();
    }
  }
}
