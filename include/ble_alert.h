#pragma once

#include "fsm.h"

void ble_init();
bool ble_send_alert(const EventRecord& r);