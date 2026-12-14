#include <Arduino.h>
#include <Wire.h>
#include "imu_sampling.h"

LSM6DS3 imu(I2C_MODE, 0x6A);
int16_t buf[WINDOW_N][6];

//true = read the FIFO in bursts (fast, fewer slips); false = library's word-by-word fifoRead()
#define FIFO_BURST_READ true
#define SAMPLES_PER_READ 5 //Wire's receive buffer is 64 bytes -> at most 5 samples (60 bytes) per read

void imu_init() {
  imu.settings.gyroSampleRate = SAMPLE_RATE_HZ;
  imu.settings.accelSampleRate = SAMPLE_RATE_HZ;
  imu.settings.fifoSampleRate = SAMPLE_RATE_HZ;
  imu.settings.gyroFifoEnabled = 1;
  imu.settings.gyroFifoDecimation = 1;
  imu.settings.accelFifoEnabled = 1;
  imu.settings.accelFifoDecimation = 1;
  imu.settings.fifoThreshold = WINDOW_N * 6; //watermark in words

  //startup error check
  if (imu.begin() != 0) {
    Serial.println("IMU error");
    pinMode(LED_RED, OUTPUT);
    while (1) {
      digitalWrite(LED_RED, !digitalRead(LED_RED));
      delay(100);
    }
  }
  Wire.setClock(400000); //fast-mode I2C: shorter reads

  imu.fifoBegin(); //continuous mode
  imu.writeRegister(LSM6DS3_ACC_GYRO_FIFO_CTRL4, 0); //library enables DS3/DS4; disable
  imu.fifoClear();
}

bool imu_window_ready() {
  return imu.fifoGetStatus() & 0x8000; //watermark reached
}

//Gets words currently stored in the FIFO (DIFF_FIFO, 12 bits)
static uint16_t fifo_words() {
  return imu.fifoGetStatus() & 0x0FFF;
}

//Which word of the 6-word pattern (gx gy gz ax ay az) the FIFO will output next
static uint16_t fifo_pattern() {
  uint8_t b[2] = {0, 0};
  imu.readRegisterRegion(b, LSM6DS3_ACC_GYRO_FIFO_STATUS3, 2);
  return (((uint16_t)(b[1] & 0x03) << 8) | b[0]) % 6;
}

bool fillBuffer() {
  if (imu.fifoGetStatus() & 0x4000) {
    Serial.println("[IMU] FIFO overrun");
  }

  //Re-align: drop words until the next read is gx, so columns can't shift
  uint16_t p = fifo_pattern();
  if (p != 0) {
    Serial.print("[IMU] FIFO misaligned by ");
    Serial.print(p);
    Serial.println(" words, realigning");
    for (int k = p; k < 6; k++) {
      imu.fifoRead();
    }
  }

  //Wait for a full window (at most a few ms after dropping < 6 words)
  while (fifo_words() < WINDOW_N * 6) {
  }

  if (FIFO_BURST_READ) {
    //Burst-read whole samples (12 bytes each). The sensor rolls the address back
    //from FIFO_DATA_OUT_H to _L, so one transaction returns consecutive words.
    //Wire's receive buffer is 64 bytes -> at most 5 samples per transaction.
    uint8_t raw[SAMPLES_PER_READ * 12];
    for (int i = 0; i < WINDOW_N; i += SAMPLES_PER_READ) {
      int n = min(SAMPLES_PER_READ, WINDOW_N - i);
      imu.readRegisterRegion(raw, LSM6DS3_ACC_GYRO_FIFO_DATA_OUT_L, n * 12);
      for (int s = 0; s < n; s++) {
        for (int j = 0; j < 6; j++) {
          const uint8_t* w = &raw[(s * 6 + j) * 2];
          buf[i + s][j] = (int16_t)((uint16_t)w[0] | ((uint16_t)w[1] << 8));
        }
      }
    }
  }
  else {
    for (int i = 0; i < WINDOW_N; i++) {
      for (int j = 0; j < 6; j++) {
        buf[i][j] = imu.fifoRead();
      }
    }
  }

  //After a whole number of 6-word samples the next word must be gx again.
  //If not, a word slipped mid-window and some columns are shifted: discard it.
  return fifo_pattern() == 0;
}

void readBuffer() {
  for (int i = 0; i < WINDOW_N; i++) {
    for (int j = 0; j < 3; j++) {
      Serial.print(imu.calcGyro(buf[i][j]), 2);
      Serial.print(' ');
    }
    for (int j = 3; j < 6; j++) {
      Serial.print(imu.calcAccel(buf[i][j]), 3);
      Serial.print(' ');
    }
    Serial.println();
  }
}
