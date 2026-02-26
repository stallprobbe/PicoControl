#include <BLE.h>

/* 
 *  PROJEKT: Pico 2 W - BLE Sensor & Ventilkontroll (Filtrerad Version)
 *  FUNKTION: Innehåller mjukvarufilter för att motverka "gung" från hästen.
 */

// --- Inställningar ---
const float HJUL_OMKRETS = 2.0;    
const int PULSER_PER_VARV = 4;     
const unsigned long VALVE_MIN_TIME = 1000; 

// --- Filter-inställningar ---
const float MAX_ACCELERATION = 8.0;  // Max km/h ökning per 200ms (justera vid behov)
const float MAX_KMH = 50.0;          // Rimlig maxhastighet
float last_valid_kmh = 0;            // Sparar föregående godkända hastighet

// --- Pins ---
const int pin_tryck = 26;          
const int pin_ventil_ut = 15;      
const int pin_signal_in = 14;      
const int pin_hastighet = 13;      
const int pin_mode_select = 12;    
const int pin_reset = 11;          

// --- Globala Variabler ---
volatile int pulse_count = 0;
bool ble_ventil_cmd = false;       
bool valve_status = false;         
bool valve_locked = false;         
unsigned long last_speed_time = 0;
unsigned long last_valve_change = 0;

void speed_isr() {
  pulse_count++;
}

struct SensorPacket {
    float tryck;    
    float kmh;      
    uint8_t status; 
} __attribute__((packed));

class MyVehicleService : public BLEService, public BLECharacteristicCallbacks, public BLEServerCallbacks {
  public:
    static constexpr const char *SERVICE_UUID   = "0000181a-0000-1000-8000-00805f9b34fb";
    static constexpr const char *CHAR_DATA_UUID  = "00002a6d-0000-1000-8000-00805f9b34fb";
    static constexpr const char *CHAR_CTRL_UUID  = "0000ff02-0000-1000-8000-00805f9b34fb";

    MyVehicleService() : BLEService(BLEUUID(SERVICE_UUID)) {
      cData = new BLECharacteristic(BLEUUID(CHAR_DATA_UUID), BLERead | BLENotify);
      cCtrl = new BLECharacteristic(BLEUUID(CHAR_CTRL_UUID), BLEWrite | BLEWriteWithoutResponse);
      cCtrl->setCallbacks(this);
      addCharacteristic(cData);
      addCharacteristic(cCtrl);
    }

    void updateAll(float p, float v, bool s) {
      SensorPacket pkt;
      pkt.tryck = p;
      pkt.kmh = v;
      pkt.status = s ? 0x01 : 0x00;
      cData->setValue((uint8_t*)&pkt, sizeof(pkt));
    }

    bool connected = false;

  private:
    void onWrite(BLECharacteristic *c) override {
      if (c == cCtrl && c->valueLen() > 0) {
        const uint8_t* data = (const uint8_t*)c->valueData();
        ble_ventil_cmd = (data[0] == 0x01);
      }
    }
    void onConnect(BLEServer *s) override { connected = true; }
    void onDisconnect(BLEServer *s) override { connected = false; }
    BLECharacteristic *cData, *cCtrl;
};

MyVehicleService svc;

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(pin_ventil_ut, OUTPUT);
  pinMode(pin_signal_in, INPUT_PULLDOWN);
  pinMode(pin_hastighet, INPUT_PULLUP);
  pinMode(pin_mode_select, INPUT_PULLDOWN);
  pinMode(pin_reset, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(pin_hastighet), speed_isr, RISING);

  BLE.begin("PRD_1");
  BLE.server()->setCallbacks(&svc);
  BLE.server()->addService(&svc);
  BLE.startAdvertising();
}

void loop() {
  unsigned long now = millis();

  // 1. Sensoruppdatering (5 Hz)
  if (now - last_speed_time >= 200) {
    float dt = (now - last_speed_time) / 1000.0;
    
    // Beräkna rå hastighet
    float rps = (pulse_count / (float)PULSER_PER_VARV) / dt;
    float raw_kmh = rps * HJUL_OMKRETS * 3.6;
    float filtered_kmh = last_valid_kmh;

    // --- FILTER LOGIK ---
    // Om ingen puls kommit, sänk hastigheten gradvis eller nolla direkt
    if (pulse_count == 0) {
        filtered_kmh = 0;
    } 
    // Om hastighetsändringen är rimlig (acceleration-validering)
    else if (abs(raw_kmh - last_valid_kmh) <= MAX_ACCELERATION && raw_kmh <= MAX_KMH) {
        filtered_kmh = raw_kmh;
    }
    // Om det är ett jättehopp från noll, kan det vara gung - vi kräver två mätningar
    else if (last_valid_kmh == 0 && raw_kmh > MAX_ACCELERATION) {
        filtered_kmh = 0; // Ignorera första "spiken"
    }

    last_valid_kmh = filtered_kmh;
    pulse_count = 0;
    last_speed_time = now;

    float tryck = (analogRead(pin_tryck) / 4095.0) * 100.0; 

    if (svc.connected) {
      svc.updateAll(tryck, filtered_kmh, valve_status);
    }
    
    // Debug
    static unsigned long last_debug = 0;
    if (now - last_debug > 2000) {
        Serial.print("Fart (Filter): "); Serial.print(filtered_kmh, 1);
        Serial.print(" km/h | Rå: "); Serial.println(raw_kmh, 1);
        last_debug = now;
    }
  }

  // 2. Reset & Ventil-logik (Samma som tidigare)
  if (digitalRead(pin_reset) == LOW) { if (valve_locked) valve_locked = false; }

  bool desired_state;
  if (digitalRead(pin_mode_select) == HIGH) {
    desired_state = ble_ventil_cmd;
  } else {
    if (digitalRead(pin_signal_in) == HIGH && !valve_locked) {
      valve_locked = true;
    }
    desired_state = !valve_locked; 
  }

  if (desired_state != valve_status) {
    if (now - last_valve_change > VALVE_MIN_TIME) {
      valve_status = desired_state;
      digitalWrite(pin_ventil_ut, valve_status ? HIGH : LOW);
      last_valve_change = now;
    }
  }
}
