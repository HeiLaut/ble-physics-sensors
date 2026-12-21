

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---- Pin-Configuration ----
// LS4568 SIGNAL: 22, LED: 33 /LED Output must be disabled (Signal PIN22)
//LS 1 Signal: 26, LED: 32
#define SIGNAL_PIN 26
#define BUTTON_PIN 27
#define SDA_PIN 16   
#define SCL_PIN 17
#define LED_PIN 32
#define LED_BUILTIN 22

// ---- OLED ----
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define NAME "Einzel_Lichtschranke"//"Einzel-Lichtschranke A"

Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

volatile int n = 0;
volatile int t1 = 0;
volatile int t2 = 0;
volatile int timeArray[3] = {0, 0, 0};
// Mitte der Verdunklung je Durchgang (us), fuer die Pendel-Periodendauer.
// Die Mitte entspricht dem Durchgang der Pendelmitte, unabhaengig von
// Groesse/Form des Pendelkoerpers und von der Geschwindigkeit.
volatile unsigned long midArray[4] = {0, 0, 0, 0};
volatile float laufT = 0;
volatile float pendelT = 0;
volatile float pendelF = 0;
volatile bool newEvent = false;
volatile unsigned long lastRise = 0;
const unsigned long DEBOUNCE_US = 2000; // Startwert, ggf. anpassen

float verdT = 0;
bool stopped = 0;
bool cleared = 0;
bool synced = 0;

volatile float t = 0;
// ---- Mode/Taster ----
// 0 = Laufzeit, 1 = Verdunklung, 2 = Pendel

int mode = 0;
bool lastButtonState = HIGH;   


#define SERVICE_UUID   "4691d4d7-0009-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0009-4000-8000-000000000001"  // runtime
#define CHAR_UUID_LT   "4691d4d7-0009-4000-8000-000000000002"  // signal time
#define CHAR_UUID_DT   "4691d4d7-0009-4000-8000-000000000003"  // shadowing time
#define CHAR_UUID_SD   "4691d4d7-0009-4000-8000-000000000004"  // period
#define CHAR_UUID_N    "4691d4d7-0009-4000-8000-000000000005"  // count
#define CHAR_UUID_ET   "4691d4d7-0009-4000-8000-000000000006" //event time 

BLECharacteristic *pCharT, *pCharLT, *pCharDT, *pCharSD, *pCharN, *pCharET;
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

void IRAM_ATTR isr1() {
if (digitalRead(SIGNAL_PIN)) {
  unsigned long now = micros();
  if (now - lastRise < DEBOUNCE_US) return; 
  n++;
  lastRise = now;
  t1 = (int)now;
  timeArray[0] = timeArray[1];
  timeArray[1] = timeArray[2];
  timeArray[2] = t1;
  // Mitte zwischen letzter fallender Flanke (t2) und dieser steigenden Flanke
  unsigned long fall = (unsigned long)t2;
  midArray[0] = midArray[1];
  midArray[1] = midArray[2];
  midArray[2] = midArray[3];
  midArray[3] = fall + (now - fall) / 2;
  newEvent = true;
} else {
  t2 = (int)micros();
}
}


void setup() {
  Serial.begin(115200);

  BLEDevice::init(NAME);
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(BLEUUID(SERVICE_UUID), 30);
  pCharT  = createChar(pService, CHAR_UUID_T);
  pCharLT = createChar(pService, CHAR_UUID_LT);
  pCharDT = createChar(pService, CHAR_UUID_DT);
  pCharSD = createChar(pService, CHAR_UUID_SD);
  pCharN = createChar(pService, CHAR_UUID_N);
  pCharET = createChar(pService, CHAR_UUID_ET);



  pService->start();
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->start();


  Wire.begin(SDA_PIN, SCL_PIN);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("failed to start SSD1306 OLED"));
    while (1);
  }

  pinMode(SIGNAL_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  attachInterrupt(digitalPinToInterrupt(SIGNAL_PIN), isr1, CHANGE);

  //if signal pin is connected to 22 (internal LED-PIN) then disable internal LED
  if(SIGNAL_PIN != 22){
   pinMode(LED_BUILTIN, OUTPUT);
   digitalWrite(LED_BUILTIN, LOW);
  }
}

void loop() {
   if (digitalRead(SIGNAL_PIN)) {
    digitalWrite(LED_PIN, HIGH);  
  }else{
    digitalWrite(LED_PIN,LOW);

  }

  bool reading = digitalRead(BUTTON_PIN);

  if (reading == LOW && lastButtonState == HIGH) {
    mode++;
    mode %= 4;
    delay(50);
    //Serial.println("press");
  }

  lastButtonState = reading;

   if(digitalRead(SIGNAL_PIN)){
    verdT = abs((float)t1 - (float)t2) * 0.000001f;
  }
      t  = 0.000001f * (float)micros();
   if (deviceConnected) {

      String sT       = String(t,4);
      pCharT->setValue(sT.c_str());       pCharT->notify();
      delay(20);
   }


  
  if (newEvent) {
    newEvent = false;
    float eT  = 0.000001f * (float)t1;
    laufT   = (timeArray[2] - timeArray[1]) * 0.000001f;
    // Werte der ISR in einem Rutsch kopieren (sonst evtl. halb aktualisiert)
    noInterrupts();
    unsigned long m0 = midArray[0], m1 = midArray[1], m2 = midArray[2], m3 = midArray[3];
    int nNow = n;
    interrupts();
    // Periode = Mitte jetzt minus Mitte vorletzter Durchgang.
    // Ab der 2. Periode Mittelwert der letzten beiden Perioden
    // (je eine pro Durchgangsrichtung, gleicht kleine Spruenge aus).
    if (nNow >= 4) {
      pendelT = ((m3 - m1) + (m2 - m0)) * 0.5e-6f;
    } else if (nNow >= 3) {
      pendelT = (m3 - m1) * 0.000001f;
    }
    pendelF = (pendelT > 0) ? 1.0f / pendelT : 0;
    Serial.print("t(s),");    Serial.print(eT, 4);
    Serial.print(",tL(s),");  Serial.print(laufT, 4);
    Serial.print(",tV(s),");  Serial.print(verdT, 4);
    Serial.print(",T(s),");   Serial.print(pendelT, 4);
    Serial.print(",n,");      Serial.println(nNow);
     if (deviceConnected) {
   // String sT       = String(t,4);
    String sLaufT   = String(laufT,4);
    String sVerdT   = String(verdT,4);
    String sPendelT = String(pendelT,4);//pendelT
    String sN = String(n);
    String sET = String(eT,4);


    pCharN->setValue(sN.c_str()); pCharN->notify();
   // pCharT->setValue(sT.c_str());       pCharT->notify();
    pCharLT->setValue(sLaufT.c_str());  pCharLT->notify();
    pCharDT->setValue(sVerdT.c_str());  pCharDT->notify();
    pCharSD->setValue(sPendelT.c_str()); pCharSD->notify();
    pCharET->setValue(sET.c_str()); pCharET->notify();


    //delay(500);
  }
  }


 
 
  oled.clearDisplay();
  oled.setTextColor(WHITE);

  if(mode == 0){
    oled.setTextSize(1);
    oled.setCursor(5,0);  oled.print("Laufzeit");
    oled.setTextSize(2);
    oled.setCursor(5,10); oled.print(laufT,3); oled.print(" s");
  }
  if(mode == 1){
    oled.setTextSize(1);
    oled.setCursor(5,0);  oled.print("Verdunklung");
    oled.setTextSize(2);
    oled.setCursor(5,10); oled.print(verdT,4); oled.print(" s");
  }
  if(mode == 2){
    oled.setTextSize(1);
    oled.setCursor(5,0);  oled.print("Pendel T");
    oled.setTextSize(2);
    oled.setCursor(5,10); oled.print(pendelT,3); oled.print(" s");
  }
   if(mode == 3){
    oled.setTextSize(1);
    oled.setCursor(5,0);  oled.print("Pendel f");
    oled.setTextSize(2);
    oled.setCursor(5,10); oled.print(pendelF,3); oled.print(" Hz");
  }

  oled.setTextSize(1);
  oled.setCursor(120,0);
  oled.print(mode);
  oled.display();
}