# JXT Automated Emergency Alert System

An ESP32-based automated crash detection and emergency alert system. This system monitors vehicle impact forces in real-time, provides a warning countdown to prevent false alarms, and automatically broadcasts GPS coordinates via SMS to designated emergency contacts if an accident is detected.

---

## 📁 Project Structure

The project files are structured as follows:

```text
Final/
├── Final.ino                  # Main emergency alert system firmware
├── README.md                  # System documentation and setup guide (this file)
└── Diagnostics/
    └── Diagnostics.ino        # Interactive hardware diagnostics utility
```

---

## 🛠️ Hardware Component & Pin Mapping

The project is designed for the **ESP32** microcontroller. Below is the wiring connection mapping for the core modules:

| Component | ESP32 Pin | Description |
| :--- | :--- | :--- |
| **MPU6050 Accelerometer** | GPIO 21 (SDA)<br>GPIO 22 (SCL) | I2C communication (Address: `0x68`) |
| **NEO-6M GPS Module** | GPIO 32 (RX)<br>GPIO 33 (TX) | Serial connection (`HardwareSerial 1`) |
| **SIM800L GSM Module** | GPIO 16 (RX)<br>GPIO 17 (TX) | Serial connection (`HardwareSerial 2`) |
| **Buzzer** | GPIO 4 | Warning sound indicator |
| **Cancel Button** | GPIO 13 | B3F external button for disarming alarms |

---

## ⚙️ How It Works (System State Machine)

The system operates using a state machine with four key states:

```mermaid
stateDiagram-v2
    [*] --> STATE_MONITORING : Setup & Calibration
    STATE_MONITORING --> STATE_WARNING : Impact > 3.0 G detected
    STATE_WARNING --> STATE_MONITORING : Cancel Button Pressed
    STATE_WARNING --> STATE_SENDING_SMS : 15-second Timeout
    STATE_SENDING_SMS --> STATE_HALTED : All SMS broadcasted
    STATE_HALTED --> [*] : Physical Reset Required
```

1. **`STATE_MONITORING`** (Default State)
   - Reads accelerometer inputs from the **MPU6050**.
   - Calculates the net G-force: $G_{\text{total}} = \sqrt{G_x^2 + G_y^2 + G_z^2}$.
   - If the G-force exceeds `3.0 G` (configurable via `CRASH_G_THRESHOLD`), it triggers a crash alert and moves to the warning state.

2. **`STATE_WARNING`**
   - Initiates a 15-second countdown timer.
   - Toggles the warning buzzer rapidly (every 250ms) to alert passengers.
   - If passengers are safe and it is a false alarm, pressing the **Cancel Button** (GPIO 13) disarms the system and returns it to `STATE_MONITORING`.
   - If the 15 seconds expire without manual cancellation, the system proceeds to escalate the situation.

3. **`STATE_SENDING_SMS`**
   - Activates the buzzer continuously.
   - Fetches current GPS coordinates from the **NEO-6M** module.
   - Constructs an emergency SMS with a Google Maps URL containing the coordinates.
   - Broadcasts the SMS sequentially to all registered emergency contact numbers.
   - Transitions to the halted state.

4. **`STATE_HALTED`**
   - Disables the buzzer.
   - Halts all activities to prevent spamming the cellular network.
   - Requires a physical reset (pressing the ESP32's `EN`/`RST` button) to arm the system again.

---

## 🚦 System Initialization & Calibration

Upon boot, the system conducts a strict modules verification phase:
- **GSM Network Lock:** Queries the cell tower (`AT+CREG?`) for up to 20 seconds. It checks for a Home registration (`0,1`) or Roaming registration (`0,5`).
- **GPS Acquisition:** Waits until the GPS module obtains a valid satellite position lock. 
  > [!TIP]
  > Since satellite locks can take time indoors, you can **press the Cancel Button** (GPIO 13) to skip the GPS calibration phase and boot the device with the monitoring mode immediately.

---

## 📂 Code Setup & Configuration

### Emergency Contacts Setup
To customize the emergency contacts, look at lines 28–33 of [Final.ino](file:///c:/Users/joshu/OneDrive/Documents/Arduino/Final/Final.ino):

```cpp
const int NUM_CONTACTS = 4;
const String EMERGENCY_PHONES[NUM_CONTACTS] = {
  "+919847013211", // Contact 1
  "+918590955250", // Contact 2
  "+919495804753"
};
```

> [!WARNING]
> **Array Size Mismatch Warning:** 
> In the provided sketch, `NUM_CONTACTS` is set to `4`, but only `3` phone numbers are defined in the initializer list. This leaves the fourth slot empty (`""`). During an emergency broadcast, the system will attempt to send an SMS to an empty contact number, which can cause network processing errors or delays. 
> 
> *Fix:* Update `NUM_CONTACTS` to `3` or add a fourth phone number to complete the array.

### Main Libraries Required
Ensure you have the following libraries installed in your Arduino IDE:
- `TinyGPS++` by Mikal Hart (for GPS parsing)
- `Wire` (built-in for I2C)

---

## 🔍 Hardware Diagnostics & Testing

To test the physical components individually without triggering the emergency alert sequence, you can flash the [Diagnostics.ino](file:///c:/Users/joshu/OneDrive/Documents/Arduino/Final/Diagnostics/Diagnostics.ino) sketch.

This utility provides an interactive Serial Monitor menu to run specific hardware tests:
- **[1] Test Buzzer & Button:** Press the cancel button to sound the buzzer. Press `X` on your keyboard to exit.
- **[2] Test MPU6050:** Streams real-time X, Y, Z, and total G-force calculations. Press `X` to exit.
- **[3] Test NEO-6M GPS:** Displays raw NMEA sentences received from the GPS module. Useful for debugging serial communication or checking satellite visibility. Press `X` to exit.
- **[4] Test SIM800L GSM (AT Passthrough):** Allows you to send custom AT commands directly from the Serial Monitor (e.g., `AT`, `AT+CSQ` for signal strength) to test the cell modem connection. Press `X` to exit.

To run this:
1. Open the [Diagnostics.ino](file:///c:/Users/joshu/OneDrive/Documents/Arduino/Final/Diagnostics/Diagnostics.ino) file in the Arduino IDE.
2. Select your ESP32 board and target port.
3. Flash the code.
4. Open the Serial Monitor set to `115200` baud rate to interact with the diagnostic utility.

---

## 🛠️ Troubleshooting

- **Buzzer stays on constantly after alert:** This is normal behavior after sending SMS. The system enters `STATE_HALTED` to prevent further network transmission and requires a physical reset.
- **GPS not locking:** Ensure the antenna has a clear line of sight to the sky. If testing indoors, press the cancel button to bypass calibration.
- **GSM fails to register:** Verify that the SIM card has active credit, is unlocked (no PIN code active), and that the SIM800L has sufficient power (SIM800L requires peaks of 2A current, so a external power supply is highly recommended).
