#include <Wire.h>
#include <HardwareSerial.h>
#include <TinyGPS++.h>

// --- Pin Definitions (Matching your Project) ---
const int SDA_PIN = 21;
const int SCL_PIN = 22;
const int MPU_ADDR = 0x68; 

HardwareSerial gpsSerial(1);
const int GPS_RX_PIN = 32; 
const int GPS_TX_PIN = 33; 

HardwareSerial sim800l(2);
const int SIM_RX_PIN = 16; 
const int SIM_TX_PIN = 17; 

const int BUZZER_PIN = 4;
const int CANCEL_BUTTON_PIN = 13; 

TinyGPSPlus gps;

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  // Initialize Pins
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(CANCEL_BUTTON_PIN, INPUT_PULLUP);

  // Initialize Serials
  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  sim800l.begin(9600, SERIAL_8N1, SIM_RX_PIN, SIM_TX_PIN);

  // Initialize I2C for MPU6050
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // Power management register
  Wire.write(0x00); // Wake up the MPU
  Wire.endTransmission();

  printMenu();
}

void loop() {
  if (Serial.available() > 0) {
    char choice = Serial.read();
    
    if (choice == '1') testBuzzerAndButton();
    else if (choice == '2') testMPU6050();
    else if (choice == '3') testGPS();
    else if (choice == '4') testGSM();
    else if (choice == '\n' || choice == '\r') { /* Ignore line endings */ }
    else {
      Serial.println("\nInvalid choice. Please select 1, 2, 3, or 4.");
      printMenu();
    }
  }
}

void printMenu() {
  Serial.println("\n========================================");
  Serial.println("  SYSTEM HARDWARE DIAGNOSTIC MENU");
  Serial.println("========================================");
  Serial.println("Send a number to begin a test:");
  Serial.println(" [1] Test Buzzer & Button");
  Serial.println(" [2] Test MPU6050 (Gyro/Accel)");
  Serial.println(" [3] Test NEO-6M GPS");
  Serial.println(" [4] Test SIM800L GSM (AT Command Mode)");
  Serial.println("========================================\n");
}

// ==========================================
// TEST 1: BUZZER & BUTTON
// ==========================================
void testBuzzerAndButton() {
  Serial.println("\n--- RUNNING TEST 1: BUZZER & BUTTON ---");
  Serial.println("Press the button to sound the buzzer.");
  Serial.println("Send 'X' to exit test.");
  
  while (true) {
    if (digitalRead(CANCEL_BUTTON_PIN) == LOW) {
      digitalWrite(BUZZER_PIN, HIGH);
      Serial.println("Button is PRESSED!");
      delay(100); // Simple debounce
    } else {
      digitalWrite(BUZZER_PIN, LOW);
    }
    
    // Check for exit command
    if (Serial.available()) {
      if (toupper(Serial.read()) == 'X') break;
    }
  }
  printMenu();
}

// ==========================================
// TEST 2: MPU6050 (Direct I2C Math)
// ==========================================
void testMPU6050() {
  Serial.println("\n--- RUNNING TEST 2: MPU6050 ---");
  Serial.println("Move the sensor to see G-Force changes.");
  Serial.println("Send 'X' to exit test.");
  
  // Set to +/- 8G mode
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1C); 
  Wire.write(0x10); 
  Wire.endTransmission();

  while (true) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    Wire.requestFrom(MPU_ADDR, 6, true);
    
    int16_t rawX = (Wire.read() << 8 | Wire.read());
    int16_t rawY = (Wire.read() << 8 | Wire.read());
    int16_t rawZ = (Wire.read() << 8 | Wire.read());

    float gX = rawX / 4096.0;
    float gY = rawY / 4096.0;
    float gZ = rawZ / 4096.0;
    float totalG = sqrt(sq(gX) + sq(gY) + sq(gZ));

    Serial.print("X: "); Serial.print(gX);
    Serial.print(" | Y: "); Serial.print(gY);
    Serial.print(" | Z: "); Serial.print(gZ);
    Serial.print(" || TOTAL G-FORCE: "); Serial.println(totalG);
    
    delay(200);

    // Check for exit command
    if (Serial.available()) {
      if (toupper(Serial.read()) == 'X') break;
    }
  }
  printMenu();
}

// ==========================================
// TEST 3: NEO-6M GPS
// ==========================================
void testGPS() {
  Serial.println("\n--- RUNNING TEST 3: NEO-6M GPS ---");
  Serial.println("Streaming raw GPS NMEA data...");
  Serial.println("(If screen is blank, check TX/RX wiring. If data has no numbers, move near a window!)");
  Serial.println("Send 'X' to exit test.");
  
  while (true) {
    while (gpsSerial.available() > 0) {
      char c = gpsSerial.read();
      Serial.write(c); // Print raw GPS sentences
    }
    
    // Check for exit command
    if (Serial.available()) {
      if (toupper(Serial.read()) == 'X') break;
    }
  }
  printMenu();
}

// ==========================================
// TEST 4: SIM800L GSM (Serial Passthrough)
// ==========================================
void testGSM() {
  Serial.println("\n--- RUNNING TEST 4: SIM800L GSM ---");
  Serial.println("Type AT commands in the text box above and hit Enter.");
  Serial.println("Try typing 'AT' or 'AT+CSQ' (to check signal).");
  Serial.println("Send 'X' to exit test.");
  
  while (true) {
    // Read from GSM and print to Serial Monitor
    if (sim800l.available()) {
      Serial.write(sim800l.read());
    }
    
    // Read from Serial Monitor and send to GSM
    if (Serial.available()) {
      char c = Serial.read();
      if (toupper(c) == 'X') {
        break; // Exit test
      }
      sim800l.write(c);
    }
  }
  printMenu();
}
