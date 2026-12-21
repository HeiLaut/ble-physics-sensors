// Magnetfeldsensor (LIS2MDL) als BLE-Rohsender fuer phyphox.
// Experiment erzeugen mit: python3 tools/gen.py -d magnet
//
// Bedienung:
//   Taster kurz druecken  -> nullen (aktuelles Feld als Offset abziehen)
//   phyphox (Messung muss laufen): Button "Nullen"
//   Seriell (115200 Baud): "n" -> nullen, "r" -> Offset loeschen

// ---- Konfiguration ----
#define NAME       "Magnetfeld 1"   // Geraetename, pro Box eigene Nummer
#define INTERVAL   20               // Sendeintervall in ms (wie Multimeter/Kraftsensor)
#define ZERO_AVG   10               // Anzahl Messungen fuer den Offset beim Nullen

#define BUTTON_PIN 27
#define SDA        16
#define SCL        17

#include <Adafruit_LIS2MDL.h>
#include <Adafruit_Sensor.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>

// UUIDs aus sensors.json (magnet, id 3) - nicht von Hand aendern
#define SERVICE_UUID   "4691d4d7-0003-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0003-4000-8000-000000000001"  // Zeit (s)
#define CHAR_UUID_BX   "4691d4d7-0003-4000-8000-000000000002"  // Magnetfeld x (mT)
#define CHAR_UUID_BY   "4691d4d7-0003-4000-8000-000000000003"  // Magnetfeld y (mT)
#define CHAR_UUID_BZ   "4691d4d7-0003-4000-8000-000000000004"  // Magnetfeld z (mT)
#define CHAR_UUID_B    "4691d4d7-0003-4000-8000-000000000005"  // Magnetfeld gesamt (mT)
#define CMD_UUID_ZERO  "4691d4d7-0003-4000-8000-000000000020"  // Befehl: Nullen (Button)

Adafruit_LIS2MDL lis2mdl = Adafruit_LIS2MDL(12345);

float xo = 0, yo = 0, zo = 0;   // Offset in mT

BLECharacteristic *pCharT, *pCharBx, *pCharBy, *pCharBz, *pCharB, *pCmdZero;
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

// Rohwerte in mT (Adafruit liefert uT)
void readField(float& x, float& y, float& z) {
  sensors_event_t event;
  lis2mdl.getEvent(&event);
  x = event.magnetic.x * 0.001;
  y = event.magnetic.y * 0.001;
  z = event.magnetic.z * 0.001;
}

void zero() {
  float sx = 0, sy = 0, sz = 0, x, y, z;
  for (int i = 0; i < ZERO_AVG; i++) {
    readField(x, y, z);
    sx += x; sy += y; sz += z;
    delay(10);   // Sensor liefert 100 Werte/s
  }
  xo = sx / ZERO_AVG; yo = sy / ZERO_AVG; zo = sz / ZERO_AVG;
  Serial.println("Genullt");
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Wire.begin(SDA, SCL);
  Wire.setClock(400000);
  lis2mdl.enableAutoRange(true);
  if (!lis2mdl.begin()) {
    Serial.println("LIS2MDL nicht gefunden, Verkabelung pruefen!");
    while (1) delay(10);
  }
  lis2mdl.setDataRate(LIS2MDL_RATE_100_HZ);

  BLEDevice::init(NAME);
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(BLEUUID(SERVICE_UUID), 30);
  pCharT  = createChar(pService, CHAR_UUID_T);
  pCharBx = createChar(pService, CHAR_UUID_BX);
  pCharBy = createChar(pService, CHAR_UUID_BY);
  pCharBz = createChar(pService, CHAR_UUID_BZ);
  pCharB  = createChar(pService, CHAR_UUID_B);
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

  // Taster: nullen bei fallender Flanke
  bool button = digitalRead(BUTTON_PIN);
  if (lastButton == HIGH && button == LOW) zero();
  lastButton = button;

  // Befehl vom Smartphone
  if (cmdZero) { cmdZero = false; zero(); }

  // serielle Befehle
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "n") zero();
    else if (cmd == "r") { xo = yo = zo = 0; Serial.println("Offset geloescht"); }
  }

  // messen und senden im festen Intervall
  unsigned long now = millis();
  if (now - lastSend < INTERVAL) return;
  lastSend += INTERVAL;
  if (now - lastSend >= INTERVAL) lastSend = now;  // nach langer Pause nicht nachholen

  float x, y, z;
  readField(x, y, z);
  x -= xo; y -= yo; z -= zo;
  float b = sqrt(x * x + y * y + z * z);

  float t = 0.001 * (float)now;
  String sT  = String(t, 3);
  String sBx = String(x, 4);
  String sBy = String(y, 4);
  String sBz = String(z, 4);
  String sB  = String(b, 4);

  if (deviceConnected) {
    pCharT->setValue(sT.c_str());   pCharT->notify();
    pCharBx->setValue(sBx.c_str()); pCharBx->notify();
    pCharBy->setValue(sBy.c_str()); pCharBy->notify();
    pCharBz->setValue(sBz.c_str()); pCharBz->notify();
    pCharB->setValue(sB.c_str());   pCharB->notify();
  }

  Serial.print("t(s),");    Serial.print(sT);
  Serial.print(",Bx(mT),"); Serial.print(sBx);
  Serial.print(",By(mT),"); Serial.print(sBy);
  Serial.print(",Bz(mT),"); Serial.print(sBz);
  Serial.print(",B(mT),");  Serial.println(sB);
}
