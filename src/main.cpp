#include <Arduino.h>
#include "imu_sampling.h"   // imu, buf, imu_init(), fillBuffer()
#include "features.h"       // Features, computeAll(), compute_window_summary()
#include "labeler.h"        // label_window()
#include "fsm.h"            // fsm_init(), fsm_update()
#include "ble_alert.h"      // ble_init(), ble_send_alert()

// Cancel button — disabled for now. To enable: uncomment this block and the two
// #ifndef BUTTON_PIN
// #define BUTTON_PIN D1
// #endif

volatile bool button_flag = false;
void onButton() { button_flag = true; }          // ISR: set flag only

// Printable label names, in the same order as enum Label (window_summary.h)
static const char* const LABEL_NAMES[] = { "STILL", "STIFF", "ACTIVE", "RHYTHMIC", "INVALID" };

// One debug line per window
static void printWindow(const Features& f, Label label) {
  Serial.print("Accel RMS: "); Serial.print(f.accRms, 3);  Serial.print(' ');
  Serial.print("Gyro RMS: ");  Serial.print(f.gyroRms, 2); Serial.print(' ');
  Serial.print("Saturated: "); Serial.print(f.sat);        Serial.print(' ');
  Serial.print("Freq: ");      Serial.print(f.freq, 2);    Serial.print(' ');
  Serial.print("Per: ");       Serial.print(f.periodicity, 2); Serial.print(' ');
  Serial.print("Label: ");     Serial.println(LABEL_NAMES[label]);
}

void setup() {
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < 2000);    // wait up to 2 s for Serial Monitor

  imu_init();
  ble_init();                                     // teammate
  pinMode(LED_BUILTIN, OUTPUT);
  // pinMode(BUTTON_PIN, INPUT_PULLUP);
  // attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), onButton, FALLING);
  fsm_init();
}

void loop() {
  if (!imu_window_ready()) return;                  // wait for watermark
  fillBuffer();

  Features f = computeAll(buf, imu);
  WindowSummary s = compute_window_summary(f);
  s.label = label_window(f);
  printWindow(f, s.label);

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
