// Laser-Distanzsensor (VL53L0X) als BLE-Rohsender fuer phyphox.
// Hinweis: Sensor liefert ~40 Werte/s (Periode 25 ms), gesendet wird alle 20 ms der letzte Wert.
// Experiment erzeugen mit: python3 tools/gen.py -d laser -v laser.s -v laser.s,laser.v
//
// Bedienung:
//   Taster kurz druecken  -> nullen (aktuelle Entfernung als Offset abziehen)
//   phyphox (Messung muss laufen): Button "Nullen"
//   Seriell (115200 Baud): "n" -> nullen, "r" -> Offset loeschen
//   Nach SLEEP_S Sekunden ohne BLE-Verbindung -> Deep Sleep (auch an USB).
//   Aufwecken: Schalter aus/an oder Taster druecken.

// ---- Konfiguration ----
#define NAME       "Laser-Distanz 6"  // Geraetename, pro Box eigene Nummer
#define INTERVAL   20                 // Sendeintervall in ms (wie die anderen Boxen)
#define BUDGET_US  20000              // Messzeit VL53L0X in us (20 ms = Minimum)
#define PERIOD_MS  25                 // Messperiode, muss laenger als die Messzeit sein (sonst haengt der Sensor)
#define WATCHDOG   250                // ms ohne neuen Messwert -> Sensor neu starten
#define S_MAX      120.0f             // Rohwert begrenzen (cm), auch bei 'ausser Reichweite'
#define V_MAX      500.0f             // Geschwindigkeit begrenzen (cm/s)
#define EMA_DIST   0.2f               // Glaettung Entfernung (1 = keine)
#define EMA_VEL    0.2f               // Glaettung Geschwindigkeit (1 = keine)
#define SLEEP_S    300                // Sekunden ohne BLE-Verbindung bis zum Deep Sleep
#define WAKE_BUTTON true              // Taster weckt aus dem Deep Sleep (false, wenn kein Taster)

#define BUTTON_PIN 27
#define SDA        14
#define SCL        12

#include <Adafruit_VL53L0X.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>
#include <driver/rtc_io.h>

// UUIDs aus sensors.json (laser, id 6) - nicht von Hand aendern
#define SERVICE_UUID   "4691d4d7-0006-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0006-4000-8000-000000000001"  // Zeit (s)
#define CHAR_UUID_S    "4691d4d7-0006-4000-8000-000000000002"  // Entfernung (cm)
#define CHAR_UUID_V    "4691d4d7-0006-4000-8000-000000000003"  // Geschwindigkeit (cm/s)
#define CMD_UUID_ZERO  "4691d4d7-0006-4000-8000-000000000020"  // Befehl: Nullen (Button)

Adafruit_VL53L0X lox = Adafruit_VL53L0X();

float offset = 0;               // Offset in cm
float raw = 0;                  // letzter Rohwert (cm)
float sEma = 0, vEma = 0;       // gefilterte Werte
float sPrev = 0;                // fuer Geschwindigkeit
unsigned long tPrev = 0;        // Zeitpunkt der letzten Messung (ms)
bool emaInit = false;
unsigned long restarts = 0;     // Zaehler Neustarts (Diagnose)
unsigned long lastActive = 0;   // letzter Zeitpunkt mit Verbindung oder Tastendruck (ms)

BLECharacteristic *pCharT, *pCharS, *pCharV, *pCmdZero;
bool deviceConnected = false;

// Befehl vom Smartphone: im BLE-Callback nur Merker setzen, ausgefuehrt wird in loop().
volatile bool cmdZero = false;

class CmdCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) {
    if (c->getLength() >= 4 && c == pCmdZero) cmdZero = true;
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

void zero() {
  offset = raw;
  emaInit = false;   // Filter neu starten, sonst laeuft der Wert langsam auf 0
  Serial.println("Genullt");
}

// neuen Messwert holen, falls vorhanden; Filter und Geschwindigkeit aktualisieren
void measure() {
  if (!lox.isRangeComplete()) return;
  unsigned long now = millis();
  uint16_t mm = lox.readRangeResult();  // 0xffff = ausserhalb Messbereich
  raw = min(mm * 0.1f, S_MAX);           // mm -> cm, begrenzen
  float s = raw - offset;

  if (!emaInit) {
    sEma = s; sPrev = s; tPrev = now; vEma = 0;
    emaInit = true;
    return;
  }
  sEma = EMA_DIST * s + (1.0f - EMA_DIST) * sEma;
  float dt = 0.001f * (now - tPrev);
  if (dt > 0) {
    float v = (sEma - sPrev) / dt;
    vEma = EMA_VEL * v + (1.0f - EMA_VEL) * vEma;
  }
  sPrev = sEma;
  tPrev = now;
}

void goToSleep() {
  Serial.println("Keine BLE-Verbindung seit " + String(SLEEP_S) + " s, Deep Sleep. Aufwecken: Schalter aus/an oder Taster");
  Serial.flush();
  lox.stopRangeContinuous();
  if (WAKE_BUTTON) {
    rtc_gpio_pullup_en((gpio_num_t)BUTTON_PIN);
    rtc_gpio_pulldown_dis((gpio_num_t)BUTTON_PIN);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_PIN, 0);
  }
  esp_deep_sleep_start();
}

// Sensor initialisieren und Dauermessung starten
bool startSensor() {
  if (!lox.begin()) return false;
  lox.setMeasurementTimingBudgetMicroSeconds(BUDGET_US);
  return lox.startRangeContinuous(PERIOD_MS);
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Wire.begin(SDA, SCL);
  if (!startSensor()) {
    Serial.println("VL53L0X nicht gefunden, Verkabelung pruefen!");
    while (1) {   // LED blinkt
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      delay(200);
    }
  }

  BLEDevice::init(NAME);
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(BLEUUID(SERVICE_UUID), 20);
  pCharT = createChar(pService, CHAR_UUID_T);
  pCharS = createChar(pService, CHAR_UUID_S);
  pCharV = createChar(pService, CHAR_UUID_V);
  pCmdZero = pService->createCharacteristic(CMD_UUID_ZERO, BLECharacteristic::PROPERTY_WRITE);
  pCmdZero->setCallbacks(new CmdCallbacks());
  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->start();
}

void loop() {
  static unsigned long lastSend = 0;
  static bool lastButton = HIGH;

  measure();

  // Sensor haengt (keine neuen Messwerte) -> komplett neu initialisieren.
  // Stop/Start allein reicht nicht, falls der Sensor durch einen Spannungseinbruch
  // (BLE-Sendespitzen) zurueckgesetzt wurde und seine Konfiguration verloren hat.
  if (millis() - tPrev > WATCHDOG) {
    restarts++;
    Serial.print("Sensor haengt, neu initialisieren (Nr. ");
    Serial.print(restarts);
    Serial.print(") ... ");
    bool ok = startSensor();
    Serial.println(ok ? "ok" : "FEHLER");
    tPrev = millis();
  }

  // Taster: nullen bei fallender Flanke
  bool button = digitalRead(BUTTON_PIN);
  if (lastButton == HIGH && button == LOW) { zero(); lastActive = millis(); }
  lastButton = button;

  // Deep Sleep, wenn laengere Zeit keine BLE-Verbindung
  if (deviceConnected) lastActive = millis();
  if (millis() - lastActive > SLEEP_S * 1000UL) goToSleep();

  // Befehl vom Smartphone
  if (cmdZero) { cmdZero = false; zero(); }

  // serielle Befehle
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "n") zero();
    else if (cmd == "r") { offset = 0; emaInit = false; Serial.println("Offset geloescht"); }
  }

  // senden im festen Intervall (letzter Messwert)
  unsigned long now = millis();
  if (now - lastSend < INTERVAL) return;
  lastSend += INTERVAL;
  if (now - lastSend >= INTERVAL) lastSend = now;  // nach langer Pause nicht nachholen

  float s = constrain(sEma, -S_MAX, S_MAX);
  float v = constrain(vEma, -V_MAX, V_MAX);

  float t = 0.001 * (float)now;
  String sT = String(t, 3);
  String sS = String(s, 2);
  String sV = String(v, 1);

  if (deviceConnected) {
    pCharT->setValue(sT.c_str()); pCharT->notify();
    pCharS->setValue(sS.c_str()); pCharS->notify();
    pCharV->setValue(sV.c_str()); pCharV->notify();
  }

  Serial.print("t(s),");     Serial.print(sT);
  Serial.print(",s(cm),");   Serial.print(sS);
  Serial.print(",v(cm/s),"); Serial.println(sV);
}
