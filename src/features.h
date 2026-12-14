#pragma once
#include "LSM6DS3.h"
#include "feature_types.h"//SAMPLE_RATE_HZ, WINDOW_N, Features
#include "window_summary.h"

//Compute all features for one window.
//buf rows are FIFO order: gx, gy, gz, ax, ay, az (raw counts).
Features computeAll(const int16_t buf[WINDOW_N][6], LSM6DS3 &imu);

//Pack features into the summary the FSM consumes. label is set by the caller.
WindowSummary compute_window_summary(const Features& f);
