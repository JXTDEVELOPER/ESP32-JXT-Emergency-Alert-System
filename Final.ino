#include <Wire.h>
#include <HardwareSerial.h>
#include <TinyGPS++.h>

// --- Pin & Hardware Definitions ---
// 1. MPU6050 (I2C)
const int SDA_PIN = 21;
const int SCL_PIN = 22;
const int MPU_ADDR = 0x68; 
const float G_SCALE_FACTOR = 4096.0; // Scale for +/- 8G

// 2. NEO-6M GPS (HardwareSerial 1)
HardwareSerial gpsSerial(1);
const int GPS_RX_PIN = 32; // Connects to GPS TX
const int GPS_TX_PIN = 33; // Connects to GPS RX

// 3. SIM800L GSM (HardwareSerial 2)
HardwareSerial sim800l(2);
const int SIM_RX_PIN = 16; // Connects to SIM TX
const int SIM_TX_PIN = 17; // Connects to SIM RX

// 4. Peripherals
const int BUZZER_PIN = 4;
const int CANCEL_BUTTON_PIN = 13; // External B3F button

// --- System Configuration ---
// Define how many contacts you have, and list them in the array below
const int NUM_CONTACTS = 4;
const String EMERGENCY_PHONES[NUM_CONTACTS] = {
  "+919847013211", // Contact 1
  "+918590955250", // Contact 2
  "+919495804753"
};

const float CRASH_G_THRESHOLD = 3.0;            // 3G impact threshold
const unsigned long WARNING_TIME_MS = 15000;    // 15 seconds

// --- State Machine & Globals ---
enum SystemState {
  STATE_MONITORING,
  STATE_WARNING,
  STATE_SENDING_SMS,
  STATE_HALTED
};

SystemState currentState = STATE_MONITORING;
unsigned long warningStartTime = 0;
unsigned long lastBuzzerToggle = 0;
bool buzzerState = false;

TinyGPSPlus gps;

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  // Initialize Pins
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(CANCEL_BUTTON_PIN, INPUT_PULLUP);

  // Initialize Serial Ports
  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  sim800l.begin(9600, SERIAL_8N1, SIM_RX_PIN, SIM_TX_PIN);

  // Initialize MPU6050
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // Wake up
  Wire.write(0x00);
  Wire.endTransmission();
  
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1C); // Set to +/- 8G
  Wire.write(0x10); 
  Wire.endTransmission();

  Serial.println("\n==========================================");
  Serial.println(" JXT AUTOMATED EMERGENCY ALERT SYSTEM BOOTING ");
  Serial.println("==========================================");
  
  // --- GSM & GPS STRICT CALIBRATION PHASE ---
  calibrateModules();
  
  Serial.println("\n==========================================");
  Serial.println(" SYSTEM ARMED. Monitoring for impacts...");
  Serial.println("==========================================");
}

void loop() {
  // 1. Constantly feed GPS data in the background
  while (gpsSerial.available() > 0) {
    gps.encode(gpsSerial.read());
  }

  // 2. State Machine Logic
  switch (currentState) {
    case STATE_MONITORING:
      monitorImpacts();
      break;

    case STATE_WARNING:
      handleWarningTimer();
      break;

    case STATE_SENDING_SMS:
      executeEmergencyProtocol();
      break;

    case STATE_HALTED:
      // Do nothing. Wait for physical reset.
      break;
  }
}

// --- Core Functions ---

void calibrateModules() {
  // --- PART 1: GSM CALIBRATION ---
  Serial.println("1. Calibrating GSM Network. Please wait...");
  while(sim800l.available()) sim800l.read(); // Flush buffer
  
  bool networkLocked = false;
  for (int i = 0; i < 20; i++) {
    sim800l.println("AT+CREG?");
    delay(1000);
    String response = "";
    while(sim800l.available()) {
      response += (char)sim800l.read();
    }
    if (response.indexOf("0,1") != -1 || response.indexOf("0,5") != -1) {
      Serial.println("\n✅ GSM Network Successfully Connected!");
      networkLocked = true;
      break;
    }
    Serial.print(".");
  }

  if (!networkLocked) {
    Serial.println("\n⚠️ WARNING: GSM Network connection timeout.");
  }
  
  // --- PART 2: STRICT GPS ACQUISITION ---
  Serial.println("\n2. Acquiring GPS Satellite Lock...");
  Serial.println("   (Take device outside, or PRESS BUTTON to skip indoor wait)");
  
  bool gpsLocked = false;
  unsigned long lastDot = 0;

  while (!gpsLocked) {
    delay(10); // Feed the watchdog timer

    while (gpsSerial.available() > 0) {
      gps.encode(gpsSerial.read());
    }

    if (gps.location.isValid()) {
      Serial.println("\n✅ GPS Lock Acquired!");
      Serial.print("   Lat: "); Serial.print(gps.location.lat(), 6);
      Serial.print(" | Lng: "); Serial.println(gps.location.lng(), 6);
      gpsLocked = true;
    }

    if (digitalRead(CANCEL_BUTTON_PIN) == LOW) {
      Serial.println("\n⚠️ GPS wait skipped by user! Starting without initial lock.");
      delay(1000); 
      gpsLocked = true; 
    }

    if (millis() - lastDot > 2000) {
      Serial.print(".");
      lastDot = millis();
    }
  }
}

void monitorImpacts() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, 6, true);
  
  int16_t rawX = (Wire.read() << 8 | Wire.read());
  int16_t rawY = (Wire.read() << 8 | Wire.read());
  int16_t rawZ = (Wire.read() << 8 | Wire.read());

  float gX = rawX / G_SCALE_FACTOR;
  float gY = rawY / G_SCALE_FACTOR;
  float gZ = rawZ / G_SCALE_FACTOR;
  float totalGForce = sqrt(sq(gX) + sq(gY) + sq(gZ));

  if (totalGForce > CRASH_G_THRESHOLD) {
    Serial.println("\n!!! CRASH DETECTED !!!");
    Serial.print("Impact Force: "); Serial.print(totalGForce); Serial.println(" G");
    Serial.println("Starting 15-second warning timer...");
    
    warningStartTime = millis();
    currentState = STATE_WARNING;
  }
}

void handleWarningTimer() {
  unsigned long currentTime = millis();
  unsigned long elapsedTime = currentTime - warningStartTime;

  if (elapsedTime >= WARNING_TIME_MS) {
    Serial.println("\nTimer expired! Escalating to Emergency SMS Protocol.");
    currentState = STATE_SENDING_SMS;
    return;
  }

  if (currentTime - lastBuzzerToggle >= 250) {
    buzzerState = !buzzerState;
    digitalWrite(BUZZER_PIN, buzzerState ? HIGH : LOW);
    lastBuzzerToggle = currentTime;
    
    if (buzzerState) {
      Serial.print("Time remaining to cancel: ");
      Serial.print((WARNING_TIME_MS - elapsedTime) / 1000);
      Serial.println("s");
    }
  }

  if (digitalRead(CANCEL_BUTTON_PIN) == LOW) {
    digitalWrite(BUZZER_PIN, LOW); 
    Serial.println("\n-> CANCEL BUTTON PRESSED. Alarm disarmed.");
    Serial.println("Returning to monitoring state...");
    delay(1000); 
    currentState = STATE_MONITORING;
  }
}

void executeEmergencyProtocol() {
  digitalWrite(BUZZER_PIN, HIGH); 
  
  String alertMessage = "EMERGENCY: Accident Detected!\n";

  if (gps.location.isValid()) {
    alertMessage += "Location: http://maps.google.com/maps?q=";
    alertMessage += String(gps.location.lat(), 6) + "," + String(gps.location.lng(), 6);
  } else {
    alertMessage += "Exact GPS location currently unavailable (Searching).";
  }

  Serial.println("\n--- Initializing Mass SMS Broadcast ---");
  
  // Set GSM module to Text Mode once
  sim800l.println("AT+CMGF=1"); 
  delay(1000);

  // Loop through each contact in our array
  for (int i = 0; i < NUM_CONTACTS; i++) {
    Serial.print("\n-> Preparing to send to Contact ");
    Serial.print(i + 1);
    Serial.print(": ");
    Serial.println(EMERGENCY_PHONES[i]);

    sim800l.print("AT+CMGS=\"");
    sim800l.print(EMERGENCY_PHONES[i]);
    sim800l.println("\"");
    delay(1000);
    
    sim800l.print(alertMessage);
    delay(100);
    
    sim800l.write(26); // Send Ctrl+Z to execute
    
    Serial.println("Message queued. Waiting 5 seconds for network processing...");
    
    // CRITICAL: Give the cell tower time to process the text before sending the next one
    delay(5000); 
  }
  
  Serial.println("\nAll emergency messages sent! System halting to prevent spam.");
  digitalWrite(BUZZER_PIN, LOW);
  currentState = STATE_HALTED;
}