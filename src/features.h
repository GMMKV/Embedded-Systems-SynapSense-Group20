#pragma once
#include "LSM6DS3.h"

const int FS = 52;        // sample rate, Hz
const int N  = 52;        // samples per window (~1 s)

struct Features { float accRms, gyroRms; int sat; };

// Compute all features for one window.
// buf rows are FIFO order: gx, gy, gz, ax, ay, az (raw counts).
Features computeAll(const int16_t buf[N][6], LSM6DS3 &imu);
