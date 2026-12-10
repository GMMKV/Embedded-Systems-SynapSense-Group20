#pragma once
#include "LSM6DS3.h"
#include "features.h"     // FS, N

extern LSM6DS3 imu;       // defined in imu_sampling.cpp
extern int16_t buf[N][6]; // gx, gy, gz, ax, ay, az (FIFO order)

void imu_init();          // configure IMU + FIFO; blinks red LED forever on failure
bool imu_window_ready();  // true when the FIFO holds a full window
bool fillBuffer();        // FIFO -> buf; false if the window's columns slipped (discard it)
void readBuffer();        // print buf: gyro in dps, accel in g
