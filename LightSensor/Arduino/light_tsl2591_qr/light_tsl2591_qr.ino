// Lichtsensor (TSL2591) als BLE-Rohsender fuer phyphox.
// Hinweis: Sensor misst alle 100 ms (Integrationszeit), gesendet wird alle 20 ms der letzte Wert.
// Experiment erzeugen mit: python3 tools/gen.py -d licht
//
// Groessen:
//   E   Beleuchtungsstaerke in lx (Formel aus der Adafruit-Bibliothek)
//   IR  Infrarot-Anteil in % (Kanal IR / Kanal gesamt, Vergleichswert z. B. Gluehlampe <-> LED)
//
// Verstaerkung wird automatisch umgeschaltet (1x, 25x, 428x, 9876x), Meldung seriell.
//
// Bedienung:
//   Nach SLEEP_S Sekunden ohne BLE-Verbindung -> Deep Sleep (auch an USB).
//   Aufwecken: Schalter aus/an (mit WAKE_BUTTON true auch per Taster). Tastendruck setzt die Zeit zurueck.

// ---- Konfiguration ----
#define NAME       "Lichtsensor 1"  // Geraetename, pro Box eigene Nummer
#define INTERVAL   20               // Sendeintervall in ms (wie die anderen Boxen)
#define HIGH_COUNT 30000            // Kanal gesamt darueber -> Verstaerkung runter (Maximum bei 100 ms: 37888)
#define LOW_COUNT  1000             // Kanal gesamt darunter -> Verstaerkung hoch
#define GAIN_PAUSE 250              // ms nach dem Umschalten warten (neue Messung abwarten)
#define SLEEP_S    300              // Sekunden ohne BLE-Verbindung bis zum Deep Sleep
#define WAKE_BUTTON false            // Taster weckt aus dem Deep Sleep (false, wenn kein Taster)

// Pins je nach Board. ESP32-C3 kann nur mit GPIO 0-5 aus dem Deep Sleep wecken.
#if CONFIG_IDF_TARGET_ESP32C3      // Seeed XIAO ESP32-C3
#define BUTTON_PIN 3               // D1
#define SDA        6               // D4
#define SCL        7               // D5
#else                              // Lolin32 Lite
#define BUTTON_PIN 27
#define SDA        16
#define SCL        17
#endif

#include <Adafruit_TSL2591.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>
#if !CONFIG_IDF_TARGET_ESP32C3
#include <driver/rtc_io.h>
#endif

// UUIDs aus sensors.json (licht, id 10) - nicht von Hand aendern
#define SERVICE_UUID   "4691d4d7-000a-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-000a-4000-8000-000000000001"  // Zeit (s)
#define CHAR_UUID_E    "4691d4d7-000a-4000-8000-000000000002"  // Beleuchtungsstaerke (lx)
#define CHAR_UUID_IR   "4691d4d7-000a-4000-8000-000000000003"  // Infrarot-Anteil (%)

// Register des TSL2591 (Datenblatt)
#define TSL_ADDR    0x29
#define TSL_CMD     0xA0   // Befehlsbit, vor jede Registeradresse
#define REG_ENABLE  0x00
#define REG_CH0     0x14   // Kanal 0 (gesamt), danach Kanal 1 (IR), je 2 Byte

Adafruit_TSL2591 tsl = Adafruit_TSL2591(2591);

const tsl2591Gain_t GAINS[] = {TSL2591_GAIN_LOW, TSL2591_GAIN_MED, TSL2591_GAIN_HIGH, TSL2591_GAIN_MAX};
const char* GAIN_NAMES[]    = {"1x", "25x", "428x", "9876x"};
int gainIdx = 1;

float lux = 0, irShare = 0;     // letzte gueltige Werte
unsigned long gainChanged = 0;  // Zeitpunkt der letzten Umschaltung (ms)
unsigned long lastActive = 0;   // letzter Zeitpunkt mit Verbindung oder Tastendruck (ms)

BLECharacteristic *pCharT, *pCharE, *pCharIR;
bool deviceConnected = false;

class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer)    { deviceConnected = true; }
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    BLEDevice::getAdvertising()->start();
  }
};

BLECharacteristic* createChar(BLEService* svc, const char* uuid) {
  BLECharacteristic* c = svc->createCharacteristic(uuid, BLECharacteristic::PROPERTY_NOTIFY);
  c->addDescriptor(new BLE2902());
  return c;
}

void writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(TSL_ADDR);
  Wire.write(TSL_CMD | reg);
  Wire.write(value);
  Wire.endTransmission();
}

// Sensor einschalten und dauernd messen lassen (Power on + Messung an).
// Die Bibliothek schaltet ihn nach jeder Messung und bei setGain() wieder aus.
void startSensor() {
  writeReg(REG_ENABLE, 0x03);
}

void setGainLevel(int i) {
  gainIdx = i;
  tsl.setGain(GAINS[i]);
  startSensor();
  gainChanged = millis();
  Serial.print("Verstaerkung ");
  Serial.println(GAIN_NAMES[i]);
}

// letzte fertige Messung lesen (gesamt = sichtbar + IR, ir = nur IR)
void readChannels(uint16_t& full, uint16_t& ir) {
  Wire.beginTransmission(TSL_ADDR);
  Wire.write(TSL_CMD | REG_CH0);
  Wire.endTransmission();
  Wire.requestFrom(TSL_ADDR, 4);
  full = Wire.read() | (Wire.read() << 8);
  ir   = Wire.read() | (Wire.read() << 8);
}

void measure() {
  if (millis() - gainChanged < GAIN_PAUSE) return;   // nach dem Umschalten alten Wert behalten

  uint16_t full, ir;
  readChannels(full, ir);

  if (full > HIGH_COUNT && gainIdx > 0) { setGainLevel(gainIdx - 1); return; }
  if (full < LOW_COUNT  && gainIdx < 3) { setGainLevel(gainIdx + 1); return; }

  if (full == 0) {        // ganz dunkel
    lux = 0;
    irShare = 0;
    return;
  }
  lux = tsl.calculateLux(full, ir);
  if (lux < 0) lux = 0;   // Uebersteuerung bei 1x (ueber ca. 88000 lx)
  irShare = 100.0 * ir / full;
}

void goToSleep() {
  Serial.println("Keine BLE-Verbindung seit " + String(SLEEP_S) + " s, Deep Sleep. Aufwecken: Schalter aus/an oder Taster");
  Serial.flush();
  writeReg(REG_ENABLE, 0x00);   // Sensor aus
  if (WAKE_BUTTON) {
#if CONFIG_IDF_TARGET_ESP32C3
    esp_deep_sleep_enable_gpio_wakeup(1ULL << BUTTON_PIN, ESP_GPIO_WAKEUP_GPIO_LOW);
#else
    rtc_gpio_pullup_en((gpio_num_t)BUTTON_PIN);
    rtc_gpio_pulldown_dis((gpio_num_t)BUTTON_PIN);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_PIN, 0);
#endif
  }
  esp_deep_sleep_start();
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Wire.begin(SDA, SCL);
  while (!tsl.begin()) {   // wiederholen, damit die Meldung auch spaet geoeffnet sichtbar ist
    Serial.println("TSL2591 nicht gefunden, Verkabelung pruefen!");
    delay(1000);
  }
  tsl.setTiming(TSL2591_INTEGRATIONTIME_100MS);
  setGainLevel(gainIdx);

  BLEDevice::init(NAME);
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(BLEUUID(SERVICE_UUID), 20);
  pCharT  = createChar(pService, CHAR_UUID_T);
  pCharE  = createChar(pService, CHAR_UUID_E);
  pCharIR = createChar(pService, CHAR_UUID_IR);
  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->start();
}

void loop() {
  static unsigned long lastSend = 0;

  // Taster: setzt nur die Zeit bis zum Deep Sleep zurueck
  if (digitalRead(BUTTON_PIN) == LOW) lastActive = millis();

  // Deep Sleep, wenn laengere Zeit keine BLE-Verbindung
  if (deviceConnected) lastActive = millis();
  if (millis() - lastActive > SLEEP_S * 1000UL) goToSleep();

  // messen und senden im festen Intervall
  unsigned long now = millis();
  if (now - lastSend < INTERVAL) return;
  lastSend += INTERVAL;
  if (now - lastSend >= INTERVAL) lastSend = now;  // nach langer Pause nicht nachholen

  measure();

  float t = 0.001 * (float)now;
  String sT  = String(t, 3);
  String sE  = String(lux, 3);
  String sIR = String(irShare, 1);

  if (deviceConnected) {
    pCharT->setValue(sT.c_str());   pCharT->notify();
    pCharE->setValue(sE.c_str());   pCharE->notify();
    pCharIR->setValue(sIR.c_str()); pCharIR->notify();
  }

  Serial.print("t(s),");   Serial.print(sT);
  Serial.print(",E(lx),"); Serial.print(sE);
  Serial.print(",IR(%),"); Serial.println(sIR);
}
