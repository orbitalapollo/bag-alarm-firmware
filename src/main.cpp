/*
  OoA bag alarm PoC - bench test 01
  Board: Olimex ESP32-POE-ISO-EA (ESP32-WROOM-32UE)

  What it does
    1. First thing at power-up: buzzer OFF (GPIO14 LOW) and valve OFF (GPIO4 LOW).
       The valve output is never switched on by this test.
    2. Scans the I2C bus (SDA GPIO13, SCL GPIO16). Expect one device at 0x48 (ADS1115).
    3. Twice a second reads ADS1115 input A0 (the voltage across the 150 ohm loop
       resistor) and prints: volts, loop current in mA, pressure in bar gauge.
    4. Holding BUT1 (GPIO34, the arm button) sounds the buzzer, to prove its wiring.

  If the ADC is unplugged or not found, the readout says so and keeps retrying,
  so you can fix the wiring without restarting the board.

  Serial monitor: 115200 baud. Press RST1 on the board to see the start-up messages again.
  Do not use Serial1 in this project: this board maps Serial1 TX to GPIO4 (the valve).
*/

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

// ---- Pins (Rev A wiring, all on the UEXT1 header) ----
const int PIN_BUZZER = 14;  // UEXT pin 9 -> piezo +     (HIGH = sound)
const int PIN_VALVE  = 4;   // UEXT pin 3 -> DFR0457 signal (HIGH = coil energised)
const int PIN_SDA    = 13;  // UEXT pin 6 -> ADS1115 SDA
const int PIN_SCL    = 16;  // UEXT pin 5 -> ADS1115 SCL
const int PIN_BUT1   = 34;  // on-board BUT1 (arm button). Input only, 10k pull-up on the board, LOW when pressed

// ---- Measurement constants ----
const uint8_t ADS_ADDR        = 0x48;   // DFR0553 ADDR switch set to 0x48
const float   R_SENSE_OHM     = 150.0;  // loop resistor R1, 1 %
const float   P_AT_4MA_BAR    = -1.0;   // MPM4841A: -1 bar g at 4 mA
const float   P_AT_20MA_BAR   = +1.0;   //           +1 bar g at 20 mA
const float   I_FAULT_LOW_MA  = 3.6;    // below this: loop open or 24 V off (NAMUR NE43)
const float   I_FAULT_HIGH_MA = 21.0;   // above this: over-range or short (NAMUR NE43)

const uint32_t PRINT_PERIOD_MS = 500;   // one reading line every 0.5 s
const int      HEADER_EVERY    = 20;    // repeat the column titles every 20 lines

Adafruit_ADS1115 ads;
bool adcOk = false;

// True if a device answers at this I2C address.
bool i2cDevicePresent(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

void scanI2C() {
  Serial.println("I2C scan (SDA GPIO13, SCL GPIO16):");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    if (i2cDevicePresent(addr)) {
      Serial.printf("  device at 0x%02X%s\n", addr, addr == ADS_ADDR ? "  <- ADS1115" : "");
      found++;
    }
  }
  if (found == 0) {
    Serial.println("  nothing found: check SDA/SCL, and 3V3 + GND at the ADC board");
  }
}

// Start the ADS1115. Returns true if it answered.
bool startAdc() {
  if (!ads.begin(ADS_ADDR, &Wire)) return false;
  ads.setGain(GAIN_ONE);  // +/-4.096 V range, 0.125 mV per count; the loop gives 0.6 to 3.0 V
  return true;
}

void printHeader() {
  Serial.println();
  Serial.println("   time | ADC        | A0 volts |  loop mA |  pressure    | BUT1     | status");
}

void setup() {
  // 1. Put the outputs in a safe state before anything else.
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_VALVE, OUTPUT);
  digitalWrite(PIN_VALVE, LOW);
  pinMode(PIN_BUT1, INPUT);  // GPIO34 is input only and has no internal pull-up

  // 2. Serial. The pause gives the monitor time to connect after an upload.
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println("==============================================");
  Serial.println(" OoA bag alarm PoC - bench test 01");
  Serial.println(" Buzzer OFF (GPIO14 LOW)   Valve OFF (GPIO4 LOW)");
  Serial.println(" Hold BUT1 to test the buzzer. Press RST1 to restart.");
  Serial.println("==============================================");

  // 3. I2C bus and ADC.
  Wire.begin(PIN_SDA, PIN_SCL);
  scanI2C();
  adcOk = startAdc();
  if (adcOk) {
    Serial.println("ADS1115 OK at 0x48, gain 1 (+/-4.096 V)");
  } else {
    Serial.println("ADS1115 NOT FOUND at 0x48. Will keep retrying.");
  }
}

void loop() {
  // Buzzer test: sound only while BUT1 is held. Valve always off in this test.
  bool pressed = (digitalRead(PIN_BUT1) == LOW);
  digitalWrite(PIN_BUZZER, pressed ? HIGH : LOW);
  digitalWrite(PIN_VALVE, LOW);

  static uint32_t lastPrint = 0;
  if (millis() - lastPrint < PRINT_PERIOD_MS) return;
  lastPrint = millis();

  static int linesSinceHeader = HEADER_EVERY;
  if (linesSinceHeader >= HEADER_EVERY) {
    printHeader();
    linesSinceHeader = 0;
  }
  linesSinceHeader++;

  float seconds = millis() / 1000.0;
  const char *button = pressed ? "PRESSED" : "released";

  // Check the ADC is still answering; if it has been missing, try to start it again.
  if (!i2cDevicePresent(ADS_ADDR)) {
    adcOk = false;
  } else if (!adcOk) {
    adcOk = startAdc();
  }

  if (!adcOk) {
    Serial.printf("%6.1fs | NOT FOUND  |    -     |    -     |      -       | %-8s | check SDA 13, SCL 16, 3V3, GND\n",
                  seconds, button);
    return;
  }

  int16_t raw = ads.readADC_SingleEnded(0);
  float volts = ads.computeVolts(raw);
  float mA    = volts / R_SENSE_OHM * 1000.0;
  float bar   = P_AT_4MA_BAR + (mA - 4.0) * (P_AT_20MA_BAR - P_AT_4MA_BAR) / 16.0;

  const char *status = "loop OK";
  if (mA < I_FAULT_LOW_MA)       status = "LOOP OPEN? 24 V off or wire break";
  else if (mA > I_FAULT_HIGH_MA) status = "OVER-RANGE? check the 150R";

  Serial.printf("%6.1fs | OK (0x48)  | %6.3f V | %5.2f mA | %+6.3f bar g | %-8s | %s\n",
                seconds, volts, mA, bar, button, status);
}
