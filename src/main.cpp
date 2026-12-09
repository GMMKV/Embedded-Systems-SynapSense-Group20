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
  while (!Serial && millis() - start < 2000);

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

  WindowSummary s = compute_window_summary();
  s.label = label_window(s);

  bool pressed = button_flag;
  button_flag = false;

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