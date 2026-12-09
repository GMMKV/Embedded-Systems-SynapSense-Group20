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
