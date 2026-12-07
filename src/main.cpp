#include <Arduino.h>
#include "LSM6DS3.h"
#include <Wire.h>
#include "fsm.h"
#include "window_summary.h"
#include "features.h"     // FS, N, Features, computeAll()
#include "imu_sampling.h" // imu, buf, imu_init(), fillBuffer()

// #include "./window_summary.h"
// #include "ble_alert.h"      // teammate: BLE notify

// #include "imu_sampling.h"   // teammate: sampling + ring buffer
// #include "features.h"       // teammate: window → WindowSummary
#include "ble_alert.h"      // teammate: BLE notify
// (your labeler can live in fsm.cpp or its own labeler.h)

volatile bool button_flag = false;
void onButton() { button_flag = true; }          // ISR: set flag only

// Delete
// void ble_send_alert(const EventRecord& r);

void setup() {
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < 2000);    // wait up to 2 s for Serial Monitor

  imu_init();
  ble_init();                                     // teammate
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), onButton, FALLING);
  fsm_init();
}

void loop() {
  if (!imu_window_ready()) return;                  // wait for watermark
  fillBuffer();

  Features f = computeAll(buf, imu);
  Serial.print("Accel RMS: "); Serial.print(f.accRms, 3);  Serial.print(' ');
  Serial.print("Gyro RMS: "); Serial.print(f.gyroRms, 2); Serial.print(' ');
  Serial.print("Saturated: "); Serial.println(f.sat);

  WindowSummary s = compute_window_summary();   // teammate
  s.label = label_window(s);                    // you (option B)

  bool pressed = button_flag;
  button_flag = false;                          // read and clear

  switch (fsm_update(s, pressed, millis())) {
    case EVT_PRE_ALERT:     /* LED on / blink */            
      break;
    case EVT_CANCELLED:     /* LED off */                   
      break;
    case EVT_SEND_ALERT:    
      ble_send_alert(fsm_last_event_record()); 
      break;
    case EVT_COOLDOWN_DONE: /* LED off */                   
      break;
    case EVT_NONE:          
      break;
  }
}
// LSM6DS3 myIMU(I2C_MODE, 0x6A);

// void setup() {
//   Serial.begin(115200);
//   while (!Serial) delay(10);

//   if (myIMU.begin() != IMU_SUCCESS) {
//     Serial.println("IMU initialization failed");

//     Serial.println("Scanning internal I2C bus (Wire1)...");
//     bool found = false;
//     Wire1.begin();
//     for (uint8_t addr = 1; addr < 127; addr++) {
//       Wire1.beginTransmission(addr);
//       if (Wire1.endTransmission() == 0) {
//         Serial.print("  Device at 0x");
//         Serial.println(addr, HEX);
//         found = true;
//       }
//     }
//     if (!found) Serial.println("  No devices found. Is this the Sense board?");

//     uint8_t whoAmI = 0;
//     myIMU.readRegister(&whoAmI, LSM6DS3_ACC_GYRO_WHO_AM_I_REG);
//     Serial.print("WHO_AM_I = 0x");
//     Serial.println(whoAmI, HEX);  // expect 0x6A or 0x69
//     while (true) delay(1000);
//   }
//   Serial.println("IMU initialized");
// }

// void loop() {
//   Serial.print("Accel (g): X=");  Serial.print(myIMU.readFloatAccelX(), 3);
//   Serial.print(" Y=");            Serial.print(myIMU.readFloatAccelY(), 3);
//   Serial.print(" Z=");            Serial.print(myIMU.readFloatAccelZ(), 3);
//   Serial.print(" | Gyro (dps): X="); Serial.print(myIMU.readFloatGyroX(), 2);
//   Serial.print(" Y=");               Serial.print(myIMU.readFloatGyroY(), 2);
//   Serial.print(" Z=");               Serial.println(myIMU.readFloatGyroZ(), 2);
//   delay(200);
// }

// Delete
// void ble_send_alert(const EventRecord& r) {
//  Serial.print("ALERT  confidence=");
//  Serial.print(r.confidence);
//  Serial.print("  start_ms=");
//  Serial.print(r.start_time_ms);
// }
