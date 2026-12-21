#include <Adafruit_INA219.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>

#define SDA 21//15
#define SCL 22//13
#define NAME "Multimeter C"
Adafruit_INA219 ina219;
#define INTERVAL 20               // Sendeintervall in ms (fest, wie Kraftsensor)
unsigned long lastSend = 0;

// UUIDs aus sensors.json (multimeter, id 1) - nicht von Hand aendern
#define SERVICE_UUID   "4691d4d7-0001-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0001-4000-8000-000000000001"  // Zeit (s)
#define CHAR_UUID_U    "4691d4d7-0001-4000-8000-000000000002"  // Spannung (V)
#define CHAR_UUID_I    "4691d4d7-0001-4000-8000-000000000003"  // Stromstaerke (mA)

BLECharacteristic *pCharT, *pCharU, *pCharI;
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

void receivedData();

void setup(void) {
  Serial.begin(115200);
  
  Wire.begin(SDA, SCL);

  BLEDevice::init(NAME);
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(BLEUUID(SERVICE_UUID), 30);
  pCharT  = createChar(pService, CHAR_UUID_T);
  pCharU = createChar(pService, CHAR_UUID_U);
  pCharI = createChar(pService, CHAR_UUID_I);
  

  pService->start();
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->start();
  //uint32_t currentFrequency;
  
  //needed to select the scl and sda port for the lolin lite board Wire.begin(I2C_SDA, I2C_SCL)
  pinMode(LED_BUILTIN, OUTPUT);  
  digitalWrite(LED_BUILTIN, LOW);

  if (! ina219.begin()) {
    Serial.println("Failed to find INA219 chip");
    while (1){
    digitalWrite(LED_BUILTIN, LOW);
    delay(200);
    digitalWrite(LED_BUILTIN, HIGH);
    delay(200);
    }
  }
}
 
void loop(void) {
  // senden im festen Intervall (delay(20) ergab ~23 ms, also nur ~43 Werte/s)
  unsigned long now = millis();
  if (now - lastSend < INTERVAL) return;
  lastSend += INTERVAL;
  if (now - lastSend >= INTERVAL) lastSend = now;  // nach langer Pause nicht nachholen

  float t = 0.001 * (float)now;
  float shuntvoltage = 0;
  float busvoltage = 0;
  float current_mA = 0;
  float loadvoltage = 0;
  float power_mW = 0;

  shuntvoltage = ina219.getShuntVoltage_mV();
  busvoltage = ina219.getBusVoltage_V();
  current_mA = ina219.getCurrent_mA();
  loadvoltage = busvoltage + (shuntvoltage / 1000);
  power_mW = current_mA*loadvoltage;
  
    String sT   = String(t,3);
    String sU   = String(loadvoltage,2);
    String sI   = String(current_mA,2);
   
    if (deviceConnected) {
      pCharT->setValue(sT.c_str()); pCharT->notify();
      pCharU->setValue(sU.c_str()); pCharU->notify();
      pCharI->setValue(sI.c_str()); pCharI->notify();
    }
  
  Serial.print("t(s)");Serial.print(",");
  Serial.print(t);Serial.print(",");
  Serial.print("U(V)");Serial.print(",");
  Serial.print(loadvoltage);Serial.print(",");
  Serial.print("I(mA)");Serial.print(",");
  Serial.print(current_mA);Serial.print(",");
  Serial.print("P(mW)");Serial.print(",");
  Serial.println(power_mW);
}
