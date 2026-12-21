// Kraftsensor (eine Waegezelle, Adafruit NAU7802) als BLE-Rohsender fuer phyphox.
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
#define USE_OLED   false             // true: mit OLED-Display, false: ohne
#define NAME       "Kraftsensor 1"   // Geraetename, pro Box eigene Nummer
#define INTERVAL   20                // Sendeintervall in ms (wie Multimeter)
#define ALPHA      0.9               // Glaettung (EMA): kleiner = ruhiger, aber traeger
#define SLEEP_S    300               // Sekunden ohne BLE-Verbindung bis zum Deep Sleep
#define WAKE_BUTTON true             // Taster weckt aus dem Deep Sleep (false, wenn kein Taster)

#define BUTTON_PIN 2
#define NAU_SDA    4
#define NAU_SCL    5
#define OLED_SDA   33
#define OLED_SCL   32

#include <Adafruit_NAU7802.h>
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
Adafruit_SSD1306 display(128, 32, &Wire1, -1);   // OLED am zweiten I2C-Bus

bool oledOk = true;

#endif

// UUIDs aus sensors.json (kraft, id 2) - nicht von Hand aendern
#define SERVICE_UUID   "4691d4d7-0002-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0002-4000-8000-000000000001"  // Zeit (s)
#define CHAR_UUID_F    "4691d4d7-0002-4000-8000-000000000002"  // Kraft (N)
#define CHAR_UUID_M    "4691d4d7-0002-4000-8000-000000000003"  // Masse (g)
#define CMD_UUID_TARA  "4691d4d7-0002-4000-8000-000000000020"  // Befehl: Tarieren (Button)
#define CMD_UUID_CAL   "4691d4d7-0002-4000-8000-000000000021"  // Befehl: Kalibrieren, Referenzmasse in g

Adafruit_NAU7802 nau;   // Adresse 0x2A (fest)
Preferences prefs;
float calFactor = 2000;   // Rohwert pro Gramm, Standardwert, wird durch gespeicherten Wert ueberschrieben
float offset = 0;         // Rohwert bei leerer Waage (Tara)
float raw = 0;            // geglaetteter Rohwert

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

// Mittelwert aus n Rohwerten
float average(int n) {
  float sum = 0;
  for (int i = 0; i < n; i++) {
    while (!nau.available()) delay(1);
    sum += nau.read();
  }
  return sum / n;
}

void tare() {
  showText("Tara...");
  offset = average(20);
  raw = offset;
  Serial.println("Tariert");
}

void calibrate(float refMass) {
  float measured = average(20) - offset;
  if (refMass > 0 && measured != 0) {
    calFactor = measured / refMass;
    prefs.putFloat("calNau", calFactor);
    Serial.print("Kalibriert, calFactor = ");
    Serial.println(calFactor);
  } else {
    Serial.println("Kalibrieren fehlgeschlagen: Referenzmasse auflegen und Masse > 0 angeben");
  }
}

void goToSleep() {
  Serial.println("Keine BLE-Verbindung seit " + String(SLEEP_S) + " s, Deep Sleep. Aufwecken: Schalter aus/an oder Taster");
  Serial.flush();
  nau.enable(false);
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
  calFactor = prefs.getFloat("calNau", calFactor);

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

  Wire.begin(NAU_SDA, NAU_SCL);
  while (!nau.begin(&Wire)) {
    Serial.println("NAU7802 an 0x2A nicht gefunden");
    delay(1000);
  }
  nau.setLDO(NAU7802_3V0);
  nau.setGain(NAU7802_GAIN_128);
  nau.setRate(NAU7802_RATE_80SPS);
  for (int i = 0; i < 10; i++) {   // erste Werte nach dem Umstellen verwerfen
    while (!nau.available()) delay(1);
    nau.read();
  }
  nau.calibrate(NAU7802_CALMOD_INTERNAL);
  nau.calibrate(NAU7802_CALMOD_OFFSET);
  Serial.println("NAU7802 ok");

#if USE_OLED
  Wire1.begin(OLED_SDA, OLED_SCL);
  Wire1.setClock(400000);
  // display.begin() prueft nicht, ob das Display antwortet -> selbst pruefen
  Wire1.beginTransmission(0x3C);
  byte err = Wire1.endTransmission();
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

  delay(1000);   // Waegezelle stabilisieren
  tare();
}

void loop() {
  static float m = 0, f = 0, g = 0;
  static unsigned long lastSend = 0, lastDisplay = 0;
  static bool lastButton = HIGH;

  // neuen Messwert holen (80 Werte/s), mit EMA glaetten
  if (nau.available()) {
    raw = ALPHA * nau.read() + (1 - ALPHA) * raw;
    g = (raw - offset) / calFactor;
    m = abs(g);
    f = g * 9.81 / 1000;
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
  if (cmdCal)  { cmdCal  = false; calibrate(cmdCalMass); }

  // serielle Befehle
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "t") tare();
    else if (cmd.startsWith("k")) calibrate(cmd.substring(1).toFloat());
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
