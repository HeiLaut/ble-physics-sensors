// Kraftsensor (eine Waegezelle, HX711) als BLE-Rohsender fuer phyphox.
// Experiment erzeugen mit: python3 tools/gen.py -d kraft
//
// Bedienung:
//   Taster kurz druecken  -> tarieren
//   phyphox (Messung muss laufen): Button "Tarieren"; Tab "Kalibrieren": Referenzmasse
//     auflegen, Masse in g eingeben, "Kalibrieren" druecken
//   Seriell (115200 Baud): "t" -> tarieren, "k 100" -> kalibrieren mit 100 g Referenzmasse
//   Nach SLEEP_S Sekunden ohne BLE-Verbindung -> Deep Sleep (auch an USB).
//   Aufwecken: Schalter aus/an oder Taster druecken.

// ---- Konfiguration ----
#define USE_OLED   false              // true: mit OLED-Display, false: ohne
#define NAME       "Kraftsensor 1N" // Geraetename, pro Box eigene Nummer
#define INTERVAL   20               // Sendeintervall in ms (wie Multimeter)
#define SLEEP_S    300              // Sekunden ohne BLE-Verbindung bis zum Deep Sleep
#define WAKE_BUTTON true            // Taster weckt aus dem Deep Sleep (false, wenn kein Taster)

#define BUTTON_PIN 2
#define HX_DOUT    4
#define HX_SCK     5
#define SDA        33
#define SCL        32

#include <HX711_ADC.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#if USE_OLED
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
Adafruit_SSD1306 display(128, 32, &Wire, -1);

bool oledOk = true;

#endif

// UUIDs aus sensors.json (kraft, id 2) - nicht von Hand aendern
#define SERVICE_UUID   "4691d4d7-0002-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0002-4000-8000-000000000001"  // Zeit (s)
#define CHAR_UUID_F    "4691d4d7-0002-4000-8000-000000000002"  // Kraft (N)
#define CHAR_UUID_M    "4691d4d7-0002-4000-8000-000000000003"  // Masse (g)
#define CMD_UUID_TARA  "4691d4d7-0002-4000-8000-000000000020"  // Befehl: Tarieren (Button)
#define CMD_UUID_CAL   "4691d4d7-0002-4000-8000-000000000021"  // Befehl: Kalibrieren, Referenzmasse in g

HX711_ADC LoadCell(HX_DOUT, HX_SCK);
Preferences prefs;
float calFactor = 757.70;   // Standardwert, wird durch gespeicherten Wert ueberschrieben

BLECharacteristic *pCharT, *pCharF, *pCharM, *pCmdTara, *pCmdCal;
bool deviceConnected = false;
unsigned long lastActive = 0;   // letzter Zeitpunkt mit Verbindung oder Tastendruck (ms)

// Befehle vom Smartphone: phyphox schreibt float32 (little endian).
// Im BLE-Callback nur Merker setzen, ausgefuehrt wird in loop().
volatile bool  cmdTara = false;
volatile bool  cmdCal  = false;
volatile float cmdCalMass = 0;

bool readFloat(BLECharacteristic* c, float& v) {
  if (c->getLength() < 4) return false;
  memcpy(&v, c->getData(), 4);
  return true;
}

class CmdCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) {
    float v;
    if (!readFloat(c, v)) return;
    if (c == pCmdTara) cmdTara = true;
    else if (c == pCmdCal) { cmdCalMass = v; cmdCal = true; }
  }
};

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

void showText(const char* txt) {
#if USE_OLED
  if (!oledOk) return;
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(10, 8);
  display.print(txt);
  display.display();
#endif
}

void tare() {
  showText("Tara...");
  LoadCell.tareNoDelay();
  while (!LoadCell.getTareStatus()) LoadCell.update();
  Serial.println("Tariert");
}

void calibrate(float refMass, float measured) {
  if (refMass > 0 && measured > 0) {
    calFactor = calFactor * (measured / refMass);   // beides in g
    prefs.putFloat("calFactor", calFactor);
    LoadCell.setCalFactor(calFactor);
    Serial.print("Kalibriert, calFactor = ");
    Serial.println(calFactor);
  } else {
    Serial.println("Kalibrieren fehlgeschlagen: Referenzmasse auflegen und Masse > 0 angeben");
  }
}

void goToSleep() {
  Serial.println("Keine BLE-Verbindung seit " + String(SLEEP_S) + " s, Deep Sleep. Aufwecken: Schalter aus/an oder Taster");
  Serial.flush();
  LoadCell.powerDown();
#if USE_OLED
  if (oledOk) display.ssd1306_command(SSD1306_DISPLAYOFF);
#endif
  if (WAKE_BUTTON) {
    rtc_gpio_pullup_en((gpio_num_t)BUTTON_PIN);
    rtc_gpio_pulldown_dis((gpio_num_t)BUTTON_PIN);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_PIN, 0);
  }
  esp_deep_sleep_start();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  prefs.begin("kraftsensor", false);
  calFactor = prefs.getFloat("calFactor", calFactor);

  BLEDevice::init(NAME);
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(BLEUUID(SERVICE_UUID), 30);
  pCharT = createChar(pService, CHAR_UUID_T);
  pCharF = createChar(pService, CHAR_UUID_F);
  pCharM = createChar(pService, CHAR_UUID_M);
  CmdCallbacks* cmdCb = new CmdCallbacks();
  pCmdTara = pService->createCharacteristic(CMD_UUID_TARA, BLECharacteristic::PROPERTY_WRITE);
  pCmdTara->setCallbacks(cmdCb);
  pCmdCal  = pService->createCharacteristic(CMD_UUID_CAL,  BLECharacteristic::PROPERTY_WRITE);
  pCmdCal->setCallbacks(cmdCb);
  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->start();

  LoadCell.begin();
  LoadCell.setSamplesInUse(4);
  LoadCell.start(2000, true);   // 2 s stabilisieren, dann tarieren
  LoadCell.setCalFactor(calFactor);

#if USE_OLED
  // wie im alten Sketch erst nach BLE und Waegezelle initialisieren
  Wire.begin(SDA, SCL);
  Wire.setClock(400000);
  // display.begin() prueft nicht, ob das Display antwortet -> selbst pruefen
  Wire.beginTransmission(0x3C);
  byte err = Wire.endTransmission();
  Serial.print("OLED an 0x3C: ");
  Serial.println(err == 0 ? "gefunden" : "keine Antwort (Fehler " + String(err) + ")");
  oledOk = (err == 0) && display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  Serial.println(oledOk ? "OLED ok" : "OLED aus, laufe ohne Display weiter");
  if (oledOk) {
    display.setRotation(2);
    display.setTextColor(WHITE);
    showText("Start");
  }
#endif
}

void loop() {
  static float m = 0, f = 0, raw = 0;
  static unsigned long lastSend = 0, lastDisplay = 0;
  static bool lastButton = HIGH;

  // neuen Messwert holen (HX711 liefert 10 oder 80 Werte/s)
  if (LoadCell.update()) {
    raw = LoadCell.getData();
    m = abs(raw);
    f = raw * 9.81 / 1000;
  }

  // Taster: tarieren bei fallender Flanke
  bool button = digitalRead(BUTTON_PIN);
  if (lastButton == HIGH && button == LOW) { tare(); lastActive = millis(); }
  lastButton = button;

  // Deep Sleep, wenn laengere Zeit keine BLE-Verbindung
  if (deviceConnected) lastActive = millis();
  if (millis() - lastActive > SLEEP_S * 1000UL) goToSleep();

  // Befehle vom Smartphone
  if (cmdTara) { cmdTara = false; tare(); }
  if (cmdCal)  { cmdCal  = false; calibrate(cmdCalMass, raw); }

  // serielle Befehle
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "t") tare();
    else if (cmd.startsWith("k")) calibrate(cmd.substring(1).toFloat(), raw);
  }

  // senden im festen Intervall
  unsigned long now = millis();
  if (now - lastSend >= INTERVAL) {
    lastSend = now;
    float t = 0.001 * (float)now;
    String sT = String(t, 3);
    String sF = String(f, 3);
    String sM = String(m, 1);

    if (deviceConnected) {
      pCharT->setValue(sT.c_str()); pCharT->notify();
      pCharF->setValue(sF.c_str()); pCharF->notify();
      pCharM->setValue(sM.c_str()); pCharM->notify();
    }

    Serial.print("t(s),");  Serial.print(sT);
    Serial.print(",F(N),"); Serial.print(sF);
    Serial.print(",m(g),"); Serial.println(sM);
  }

#if USE_OLED
  // Display nur alle 150 ms aktualisieren (I2C kostet Zeit)
  if (oledOk && now - lastDisplay >= 150) {
    lastDisplay = now;
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(10, 0);  display.print(f, 3);
    display.setCursor(85, 0);  display.print('N');
    display.setCursor(10, 15); display.print(m, 1);
    display.setCursor(85, 15); display.print('g');
    display.display();
  }
#endif
}
