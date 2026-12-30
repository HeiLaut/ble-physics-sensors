

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "edge_filter.h"

#define USE_OLED true   // true: mit OLED-Display, false: ohne
#define DARK_LEVEL LOW  // Pegel am SIGNAL_PIN bei Verdunklung: LOW oder HIGH, je nach Sensor
#define DIAG false     // true: Zeiten und Fehlerzaehler einmal pro Sekunde seriell ausgeben

// ---- Pin-Configuration ----
// LS4568 SIGNAL: 22, LED: 33 /LED Output must be disabled (Signal PIN22)
//LS 1 Signal: 26, LED: 32
#define SIGNAL_PIN 26
#define BUTTON_PIN 27
#define SDA_PIN 16   
#define SCL_PIN 17
#define LED_PIN 32
#define LED_BUILTIN 22

#define NAME "Einzel_Lichtschranke"//"Einzel-Lichtschranke A"

// ---- OLED ----
#if USE_OLED
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
#endif

// ---- Flanken-Erfassung ----
// Die ISR speichert nur Zeit und Pegel jeder Flanke, ausgewertet wird in loop().
// So geht nichts verloren, waehrend BLE oder OLED beschaeftigt sind.
const uint32_t STABLE_US = 300;    // kuerzere Pulse gelten als Stoerung, 0 = Filter aus
const uint32_t DEBOUNCE_US = 2000; // Mindestabstand zweier Trigger, ggf. anpassen
const int EDGE_QUEUE_LEN = 256;

struct Edge { int64_t t; bool dark; };
QueueHandle_t edgeQueue;
volatile uint32_t edgeOverflow = 0;   // Flanken, die nicht mehr in die Queue passten
uint32_t overflowSeen = 0;
EdgeFilter edgeFilter(STABLE_US, DEBOUNCE_US);

// ---- Messwerte (nur in loop() benutzt) ----
int n = 0;
int64_t lastEnd = 0;
// Mitte der Verdunklung je Durchgang (us), fuer die Pendel-Periodendauer.
// Die Mitte entspricht dem Durchgang der Pendelmitte, unabhaengig von
// Groesse/Form des Pendelkoerpers und von der Geschwindigkeit.
int64_t midArray[4] = {0, 0, 0, 0};
float laufT = 0;
float verdT = 0;
float pendelT = 0;
float pendelF = 0;

// ---- Diagnose ----
uint32_t sendRetries = 0, sendLost = 0, confFailed = 0, confMissing = 0, bleMaxUs = 0, oledMaxUs = 0;
UBaseType_t queueMax = 0;

// ---- Mode/Taster ----
// 0 = Laufzeit, 1 = Verdunklung, 2 = Pendel

int mode = 0;
bool lastButtonState = HIGH;   
unsigned long lastButtonMs = 0;
unsigned long lastTimeMs = 0;
unsigned long lastOledMs = 0;


#define SERVICE_UUID   "4691d4d7-0009-4000-8000-000000000000"
#define CHAR_UUID_T    "4691d4d7-0009-4000-8000-000000000001"  // runtime
#define CHAR_UUID_LT   "4691d4d7-0009-4000-8000-000000000002"  // signal time
#define CHAR_UUID_DT   "4691d4d7-0009-4000-8000-000000000003"  // shadowing time
#define CHAR_UUID_SD   "4691d4d7-0009-4000-8000-000000000004"  // period
#define CHAR_UUID_N    "4691d4d7-0009-4000-8000-000000000005"  // count
#define CHAR_UUID_ET   "4691d4d7-0009-4000-8000-000000000006" //event time 

BLECharacteristic *pCharT, *pCharLT, *pCharDT, *pCharSD, *pCharN, *pCharET;
volatile bool deviceConnected = false;

// Rueckmeldungen des BLE-Stacks zum zuletzt gesendeten Wert
enum NotifyResult { NOTIFY_SKIPPED, NOTIFY_QUEUED, NOTIFY_FAILED };
volatile NotifyResult notifyResult = NOTIFY_SKIPPED;
volatile int confStatus = 0;
SemaphoreHandle_t confSem;

class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer)    { deviceConnected = true; }
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    BLEDevice::getAdvertising()->start();
  }
};

// Sofortige Antwort von notify(): angenommen, abgelehnt (z. B. Puffer voll)
// oder uebersprungen (Handy hat diesen Wert nicht abonniert)
class NotifyCallbacks : public BLECharacteristicCallbacks {
  void onStatus(BLECharacteristic* c, Status s, uint32_t code) {
    if (s == Status::SUCCESS_NOTIFY) notifyResult = NOTIFY_QUEUED;
    else if (s == Status::ERROR_GATT) notifyResult = NOTIFY_FAILED;
  }
};
NotifyCallbacks notifyCallbacks;

BLECharacteristic* createChar(BLEService* svc, const char* uuid) {
  BLECharacteristic* c = svc->createCharacteristic(uuid, BLECharacteristic::PROPERTY_NOTIFY);
  c->addDescriptor(new BLE2902());
  c->setCallbacks(&notifyCallbacks);
  return c;
}

// Spaetere Meldung des Stacks, ob der angenommene Wert wirklich weitergegeben wurde
void onGattsEvent(esp_gatts_cb_event_t event, esp_gatt_if_t gattsIf, esp_ble_gatts_cb_param_t* param) {
  if (event != ESP_GATTS_CONF_EVT) return;
  confStatus = param->conf.status;
  xSemaphoreGive(confSem);
}

// Sendet einen Wert, wartet auf die Rueckmeldung und wiederholt ihn bei einem Fehler.
// Fehlt ein einzelner Wert, passen in phyphox alle folgenden Wertepaare nicht mehr.
void sendValue(BLECharacteristic* c, const String& value) {
  unsigned long start = millis();
  while (deviceConnected) {
    xSemaphoreTake(confSem, 0);  // alte Rueckmeldung verwerfen
    notifyResult = NOTIFY_SKIPPED;
    c->setValue(value.c_str());
    c->notify();
    if (notifyResult == NOTIFY_SKIPPED) return;
    if (notifyResult == NOTIFY_QUEUED) {
      // Ohne Rueckmeldung nicht wiederholen, ein doppelter Wert wuerde genauso stoeren
      if (xSemaphoreTake(confSem, pdMS_TO_TICKS(100)) != pdTRUE) { confMissing++; return; }
      // CONGESTED: Wert ist noch in den Puffer gekommen, erst der naechste muss warten
      if (confStatus == ESP_GATT_OK || confStatus == ESP_GATT_CONGESTED) return;
      confFailed++;
    }
    if (millis() - start > 1000) { sendLost++; return; }
    sendRetries++;
    delay(2);
  }
}

void IRAM_ATTR isr1() {
  Edge e = { esp_timer_get_time(), digitalRead(SIGNAL_PIN) == DARK_LEVEL };
  BaseType_t woken = pdFALSE;
  if (xQueueSendFromISR(edgeQueue, &e, &woken) != pdTRUE) edgeOverflow = edgeOverflow + 1;
  if (woken) portYIELD_FROM_ISR();
}

// Einen Durchgang auswerten und senden. Alle Werte stammen aus demselben Ereignis.
void handlePass(const Pass& p) {
  n++;
  double eT = p.darkEnd * 1e-6;
  laufT = (p.darkEnd - lastEnd) * 1e-6;
  lastEnd = p.darkEnd;
  verdT = (p.darkEnd - p.darkStart) * 1e-6;

  midArray[0] = midArray[1];
  midArray[1] = midArray[2];
  midArray[2] = midArray[3];
  midArray[3] = p.darkStart + (p.darkEnd - p.darkStart) / 2;
  // Periode = Mitte jetzt minus Mitte vorletzter Durchgang.
  // Ab der 2. Periode Mittelwert der letzten beiden Perioden
  // (je eine pro Durchgangsrichtung, gleicht kleine Spruenge aus).
  if (n >= 4) {
    pendelT = ((midArray[3] - midArray[1]) + (midArray[2] - midArray[0])) * 0.5e-6;
  } else if (n >= 3) {
    pendelT = (midArray[3] - midArray[1]) * 1e-6;
  }
  pendelF = (pendelT > 0) ? 1.0f / pendelT : 0;

  Serial.print("t(s),");    Serial.print(eT, 4);
  Serial.print(",tL(s),");  Serial.print(laufT, 4);
  Serial.print(",tV(s),");  Serial.print(verdT, 4);
  Serial.print(",T(s),");   Serial.print(pendelT, 4);
  Serial.print(",n,");      Serial.println(n);

  if (deviceConnected) {
    uint32_t start = micros();
    sendValue(pCharN,  String(n));
    sendValue(pCharLT, String(laufT, 4));
    sendValue(pCharDT, String(verdT, 4));
    sendValue(pCharSD, String(pendelT, 4));
    sendValue(pCharET, String(eT, 4));
    bleMaxUs = max(bleMaxUs, (uint32_t)(micros() - start));
  }
}

// Gespeicherte Flanken abarbeiten (begrenzt, damit loop() auch bei Dauerstoerung weiterlaeuft)
void processEdges() {
  queueMax = max(queueMax, uxQueueMessagesWaiting(edgeQueue));
  Edge e;
  Pass p;
  for (int i = 0; i < EDGE_QUEUE_LEN; i++) {
    int64_t now = esp_timer_get_time();  // vor dem Blick in die Queue lesen
    if (xQueueReceive(edgeQueue, &e, 0) == pdTRUE) {
      if (edgeFilter.edge(e.t, e.dark, p)) handlePass(p);
      continue;
    }
    // Queue leer: letzten Wechsel bestaetigen, falls er lange genug anhaelt
    if (edgeFilter.poll(now, p)) handlePass(p);
    // Nach einem Ueberlauf den Filter wieder auf den echten Pegel bringen
    uint32_t ov = edgeOverflow;
    if (ov != overflowSeen) {
      overflowSeen = ov;
      if (edgeFilter.edge(now, digitalRead(SIGNAL_PIN) == DARK_LEVEL, p)) handlePass(p);
    }
    break;
  }
}

#if DIAG
void printDiag() {
  static unsigned long last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  Serial.printf("# n=%d BLEmax=%u us OLEDmax=%u us Queue max=%u/%d Ueberlauf=%u "
                "wiederholt=%u BLE-Fehler=%u ohne Antwort=%u verloren=%u verworfen=%u (max %u us) gesperrt=%u\n",
                n, (unsigned)bleMaxUs, (unsigned)oledMaxUs, (unsigned)queueMax, EDGE_QUEUE_LEN,
                (unsigned)edgeOverflow, (unsigned)sendRetries, (unsigned)confFailed,
                (unsigned)confMissing, (unsigned)sendLost,
                (unsigned)edgeFilter.rejected, (unsigned)edgeFilter.maxRejected,
                (unsigned)edgeFilter.locked);
}
#endif

#if USE_OLED
void drawOled() {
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
#endif

void setup() {
  Serial.begin(115200);

  confSem = xSemaphoreCreateBinary();
  BLEDevice::init(NAME);
  BLEDevice::setCustomGattsHandler(onGattsEvent);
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


#if USE_OLED
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("failed to start SSD1306 OLED"));
    while (1);
  }
#endif

  pinMode(SIGNAL_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  edgeQueue = xQueueCreate(EDGE_QUEUE_LEN, sizeof(Edge));
  edgeFilter.begin(digitalRead(SIGNAL_PIN) == DARK_LEVEL);
  attachInterrupt(digitalPinToInterrupt(SIGNAL_PIN), isr1, CHANGE);

  //if signal pin is connected to 22 (internal LED-PIN) then disable internal LED
  if(SIGNAL_PIN != 22){
   pinMode(LED_BUILTIN, OUTPUT);
   digitalWrite(LED_BUILTIN, LOW);
  }
}

void loop() {
   if (digitalRead(SIGNAL_PIN) != DARK_LEVEL) {
    digitalWrite(LED_PIN, HIGH);  
  }else{
    digitalWrite(LED_PIN,LOW);

  }

#if USE_OLED
  bool reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonState && millis() - lastButtonMs > 50) {  // 50 ms entprellen
    lastButtonMs = millis();
    lastButtonState = reading;
    if (reading == LOW) mode = (mode + 1) % 4;
  }
#endif

  processEdges();

  // Laufende Zeit der Box
  if (deviceConnected && millis() - lastTimeMs >= 100) {
    lastTimeMs = millis();
    sendValue(pCharT, String(esp_timer_get_time() * 1e-6, 4));
  }

#if DIAG
  printDiag();
#endif

#if USE_OLED
  // Anzeige ist langsam: nur 5x pro Sekunde und nur, wenn keine Flanken warten
  if (millis() - lastOledMs >= 200 && uxQueueMessagesWaiting(edgeQueue) == 0) {
    lastOledMs = millis();
    uint32_t start = micros();
    drawOled();
    oledMaxUs = max(oledMaxUs, (uint32_t)(micros() - start));
  }
#endif
  delay(1);
}
