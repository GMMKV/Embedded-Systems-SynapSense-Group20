#include <Arduino.h>
#include "imu_sampling.h"

LSM6DS3 imu(I2C_MODE, 0x6A);
int16_t buf[N][6];

void imu_init() {
  imu.settings.gyroSampleRate  = FS;
  imu.settings.accelSampleRate = FS;
  imu.settings.fifoSampleRate  = FS;
  imu.settings.gyroFifoEnabled = 1;
  imu.settings.gyroFifoDecimation  = 1;
  imu.settings.accelFifoEnabled = 1;
  imu.settings.accelFifoDecimation = 1;
  imu.settings.fifoThreshold = N * 6;   // watermark, in words

  // startup error check
  if (imu.begin() != 0) {
    Serial.println("IMU error");
    pinMode(LED_RED, OUTPUT);
    while (1) { digitalWrite(LED_RED, !digitalRead(LED_RED)); delay(100); }
  }

  imu.fifoBegin();                                   // continuous mode
  imu.writeRegister(LSM6DS3_ACC_GYRO_FIFO_CTRL4, 0); // library enables DS3/DS4; disable
  imu.fifoClear();
}

bool imu_window_ready() {
  return imu.fifoGetStatus() & 0x8000;   // watermark reached
}

void fillBuffer() {
  for (int i = 0; i < N; i++)
    for (int j = 0; j < 6; j++) buf[i][j] = imu.fifoRead();
}

void readBuffer() {
  for (int i = 0; i < N; i++) {
    for (int j = 0; j < 3; j++) { Serial.print(imu.calcGyro(buf[i][j]), 2);  Serial.print(' '); }
    for (int j = 3; j < 6; j++) { Serial.print(imu.calcAccel(buf[i][j]), 3); Serial.print(' '); }
    Serial.println();
  }
}
