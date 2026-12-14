#pragma once
#include <Arduino.h>
#include "window_summary.h"

//Events the FSM reports back to loop()
enum FSMEvent {
  EVT_NONE,
  EVT_PRE_ALERT,
  EVT_CANCELLED,
  EVT_SEND_ALERT,
  EVT_COOLDOWN_DONE
};

//Snapshot of a detected event, sent over BLE
struct EventRecord {
  uint32_t start_time_ms;
  float confidence; //0-100%: how seizure-like the episode was (see confidence_percent() in fsm.cpp)
};

void fsm_init(bool reset_reason);
FSMEvent fsm_update(const WindowSummary& summary, bool button_pressed, uint32_t now_ms);
EventRecord fsm_last_event_record();
