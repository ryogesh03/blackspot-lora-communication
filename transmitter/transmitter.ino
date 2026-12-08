// ===== Black Spot Communication - TRANSMITTER (Arduino Mega 2560) =====
// Libraries: LoRa (Sandeep Mistry), DHT sensor library, Adafruit BMP085, TinyGPSPlus
// NOT TESTED ON HARDWARE by the author of this revision - test every step in the checklist.

#include <SPI.h>
#include <LoRa.h>
#include <LiquidCrystal.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_BMP085.h>
#include <TinyGPS++.h>

// ---------------- Settings you can tune ----------------
const char  ALERT_PHONE[] = "+91XXXXXXXXXX";   // replace with your number (keep +91)
const float TEMP_LIMIT    = 40.0;              // deg C   (PPT slide 9 says 40)
const float PRES_LOW      = 980.0;             // hPa     (sea level is ~1005-1013)
const long  LORA_FREQ     = 433E6;
const int   LORA_SF       = 12;                // MUST match the receiver

const unsigned long SENSOR_EVERY_MS = 2000;    // read sensors
const unsigned long ALERT_EVERY_MS  = 10000;   // min gap between LoRa alerts
const unsigned long SMS_EVERY_MS    = 60000;   // min gap between SMS for sensor alerts
const unsigned long GAS_WARMUP_MS   = 60000;   // ignore gas sensor while it heats up

// Gas sensor: digital output (DO) by default.
// Many MQ modules pull DO LOW when gas is detected. If your alarm is inverted, change to LOW.
#define GAS_ACTIVE_LEVEL HIGH
// To use the analog output instead (wire AO to A0), uncomment the next line:
// #define USE_ANALOG_GAS
#define GAS_ANALOG_PIN A0
const int GAS_ANALOG_LIMIT = 300;              // raw 0-1023 value, tune by testing

// ---------------- Pins ----------------
LiquidCrystal lcd(7, 6, 5, 4, 3, 2);
#define DHT_PIN     24
#define DHT_TYPE    DHT11
#define GAS_PIN     25
#define BUTTON_PIN  26
#define LORA_SS     10
#define LORA_RST    9
#define LORA_DIO0   8
#define BT          Serial1     // HC-05  (TX1=18, RX1=19)
#define GSM         Serial2     // SIM800L (TX2=16, RX2=17)
#define GPS_PORT    Serial3     // NEO-6M (TX3=14, RX3=15)

DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_BMP085 bmp;
TinyGPSPlus gps;

bool bmpOK = false;
bool alertSent = false, smsSent = false;
unsigned long lastSensor = 0, lastAlert = 0, lastSms = 0;
bool lastBtn = HIGH;
unsigned long lastBtnTime = 0;
String btBuf = "";

// ---------------- Helpers ----------------
void feedGPS() {                       // call as often as possible
  while (GPS_PORT.available()) gps.encode(GPS_PORT.read());
}

void smartDelay(unsigned long ms) {    // delay that keeps reading the GPS
  unsigned long t = millis();
  while (millis() - t < ms) feedGPS();
}

void showLine(uint8_t row, String text) {
  while (text.length() < 16) text += ' ';
  lcd.setCursor(0, row);
  lcd.print(text.substring(0, 16));
}

String locationText() {
  if (gps.location.isValid() && gps.location.age() < 10000) {
    return String(gps.location.lat(), 6) + "," + String(gps.location.lng(), 6);
  }
  return "NA";
}

void sendLoRa(const String &msg) {
  LoRa.beginPacket();
  LoRa.print(msg);
  LoRa.endPacket();
  Serial.print("LoRa TX: ");
  Serial.println(msg);
}

bool sendSMS(const String &msg) {
  while (GSM.available()) GSM.read();
  GSM.println("AT+CMGF=1");
  smartDelay(500);
  while (GSM.available()) GSM.read();

  GSM.print("AT+CMGS=\"");
  GSM.print(ALERT_PHONE);
  GSM.println("\"");

  bool prompt = false;
  unsigned long t = millis();
  while (millis() - t < 5000) {        // wait for the '>' prompt
    feedGPS();
    if (GSM.available() && GSM.read() == '>') { prompt = true; break; }
  }
  if (!prompt) { Serial.println("SMS: no prompt"); return false; }

  GSM.print(msg);
  GSM.write(26);                       // Ctrl+Z

  String resp = "";
  t = millis();
  while (millis() - t < 12000) {       // wait for network confirmation
    feedGPS();
    while (GSM.available()) resp += (char)GSM.read();
    if (resp.indexOf("+CMGS") >= 0) { Serial.println("SMS sent"); return true; }
    if (resp.indexOf("ERROR") >= 0) break;
  }
  Serial.println("SMS failed: " + resp);
  return false;
}

// kind = "ALERT" (sensor) or "SOS" (button). force = ignore the SMS cooldown.
void sendEmergency(const char *kind, const String &readings, bool force) {
  String loc = locationText();
  String packet = String(kind) + "|" + readings + "|LOC:" + loc;

  showLine(0, String(kind) + " SENDING");
  showLine(1, "");
  sendLoRa(packet);                    // 1) LoRa first - it is fast
  BT.println(packet);                  // 2) phone over Bluetooth

  if (force || !smsSent || millis() - lastSms >= SMS_EVERY_MS) {   // 3) SMS (slow)
    String sms = String(kind) + "\n" + readings + "\n";
    if (loc != "NA") sms += "https://maps.google.com/?q=" + loc;
    else sms += "Loc: no GPS fix";
    bool ok = sendSMS(sms);
    smsSent = true;
    lastSms = millis();
    showLine(1, ok ? "SMS sent" : "SMS failed");
  } else {
    showLine(1, "LoRa+BT sent");
  }
  smartDelay(1500);
}

bool readGas() {
  if (millis() < GAS_WARMUP_MS) return false;       // sensor still heating
#ifdef USE_ANALOG_GAS
  return analogRead(GAS_ANALOG_PIN) > GAS_ANALOG_LIMIT;
#else
  return digitalRead(GAS_PIN) == GAS_ACTIVE_LEVEL;
#endif
}

String fmt(float v, int d) { return isnan(v) ? String("--") : String(v, d); }

void readAndProcess() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  float p = bmpOK ? bmp.readPressure() / 100.0 : NAN;
  bool gasHit  = readGas();
  bool tempBad = !isnan(t) && t > TEMP_LIMIT;
  bool presBad = !isnan(p) && p < PRES_LOW;
  bool abnormal = tempBad || presBad || gasHit;

  showLine(0, "T:" + fmt(t, 1) + " H:" + fmt(h, 0) + " G:" + (gasHit ? "1" : "0"));
  showLine(1, "P:" + fmt(p, 0) + (abnormal ? " ALERT" : " OK"));

  String readings = "T:" + fmt(t, 1) + "|H:" + fmt(h, 0) + "|P:" + fmt(p, 0) +
                    "|G:" + (gasHit ? "1" : "0");
  Serial.println(readings);

  if (abnormal && (!alertSent || millis() - lastAlert >= ALERT_EVERY_MS)) {
    alertSent = true;
    lastAlert = millis();
    sendEmergency("ALERT", readings, false);
  }
}

void checkButton() {                   // SOS button with debounce
  bool r = digitalRead(BUTTON_PIN);
  if (r != lastBtn && millis() - lastBtnTime > 50) {
    lastBtnTime = millis();
    lastBtn = r;
    if (r == LOW) sendEmergency("SOS", "Manual SOS button", true);
  }
}

void checkMessages(Stream &port) {     // text from the phone (Bluetooth) or laptop (USB) -> LoRa
  while (port.available()) {
    char c = port.read();
    if (c == '\n' || c == '\r') {
      if (btBuf.length() > 0) {
        sendLoRa("MSG|" + btBuf);
        showLine(0, "BT MSG SENT");
        showLine(1, btBuf);
        btBuf = "";
        smartDelay(1500);
      }
    } else if (btBuf.length() < 60) {
      btBuf += c;
    }
  }
}

void setup() {
  Serial.begin(9600);
  BT.begin(9600);
  GSM.begin(9600);
  GPS_PORT.begin(9600);

  pinMode(GAS_PIN, INPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  lcd.begin(16, 2);
  showLine(0, "BLACK SPOT SYS");
  dht.begin();
  bmpOK = bmp.begin();
  if (!bmpOK) showLine(1, "BMP not found");

  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    showLine(1, "LoRa Failed");
    while (1);
  }
  LoRa.setSpreadingFactor(LORA_SF);
  LoRa.enableCrc();                    // drop corrupted packets

  GSM.println("AT");                   // wake the SIM800L
  smartDelay(1000);
  GSM.println("AT+CMGF=1");
  smartDelay(1000);
  while (GSM.available()) GSM.read();

  smartDelay(1500);
  lcd.clear();
}

void loop() {
  feedGPS();
  checkButton();
  checkMessages(BT);        // Android app via HC-05
  checkMessages(Serial);    // fallback: type in the Arduino Serial Monitor (set to Newline)
  if (millis() - lastSensor >= SENSOR_EVERY_MS) {
    lastSensor = millis();
    readAndProcess();
  }
}
