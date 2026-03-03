// ===== TRANSMITTER - ESP32 Arduino 3.x Compatible =====
#include <esp_now.h>
#include <WiFi.h>
#include <Wire.h>

// ========== RECEIVER MAC ADDRESS ==========
uint8_t receiverAddress[] = {0xEC, 0xE3, 0x34, 0x1B, 0x3C, 0x08};

// ========== MPU6050 ==========
const int MPU = 0x68;
int16_t AcX, AcY, AcZ, Tmp, GyX, GyY, GyZ;

// ========== DATA STRUCTURE ==========
typedef struct struct_message {
  int speed;
  int direction;
  int turnIntensity;
} struct_message;

struct_message myData;

// ========== GESTURE VARIABLES ==========
float pitchAngle = 0;
float rollAngle = 0;
float pitchOffset = 0;
float rollOffset = 0;

int currentSpeed = 0;
const int MIN_SPEED = 80;
const int MAX_SPEED = 255;

const float PITCH_DEADZONE = 5.0;
const float ROLL_DEADZONE = 10.0;

unsigned long lastUpdate = 0;
const int UPDATE_INTERVAL = 50;  // 50ms = 20Hz

// ========== MPU6050 FUNCTIONS ==========
void readMPU6050() {
  Wire.beginTransmission(MPU);
  Wire.write(0x3B);  // Starting register
  Wire.endTransmission(false);
  Wire.requestFrom(MPU, 14, true);
  
  AcX = Wire.read() << 8 | Wire.read();
  AcY = Wire.read() << 8 | Wire.read();
  AcZ = Wire.read() << 8 | Wire.read();
  Tmp = Wire.read() << 8 | Wire.read();
  GyX = Wire.read() << 8 | Wire.read();
  GyY = Wire.read() << 8 | Wire.read();
  GyZ = Wire.read() << 8 | Wire.read();
  
  // Calculate angles
  pitchAngle = atan2((float)AcY, sqrt((float)AcX * AcX + (float)AcZ * AcZ)) * 180.0 / PI;
  rollAngle = atan2((float)AcX, sqrt((float)AcY * AcY + (float)AcZ * AcZ)) * 180.0 / PI;
  
  // Apply calibration
  pitchAngle -= pitchOffset;
  rollAngle -= rollOffset;
}

void calibrateMPU() {
  Serial.println("========================================");
  Serial.println("  CALIBRATION: Keep hand FLAT & STILL");
  Serial.println("========================================");
  delay(2000);
  
  float pitchSum = 0;
  float rollSum = 0;
  
  for (int i = 0; i < 100; i++) {
    Wire.beginTransmission(MPU);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    Wire.requestFrom(MPU, 14, true);
    
    AcX = Wire.read() << 8 | Wire.read();
    AcY = Wire.read() << 8 | Wire.read();
    AcZ = Wire.read() << 8 | Wire.read();
    Tmp = Wire.read() << 8 | Wire.read();
    GyX = Wire.read() << 8 | Wire.read();
    GyY = Wire.read() << 8 | Wire.read();
    GyZ = Wire.read() << 8 | Wire.read();
    
    float pitch = atan2((float)AcY, sqrt((float)AcX * AcX + (float)AcZ * AcZ)) * 180.0 / PI;
    float roll = atan2((float)AcX, sqrt((float)AcY * AcY + (float)AcZ * AcZ)) * 180.0 / PI;
    
    pitchSum += pitch;
    rollSum += roll;
    
    if (i % 20 == 0) Serial.print(".");
    delay(10);
  }
  Serial.println();
  
  pitchOffset = pitchSum / 100.0;
  rollOffset = rollSum / 100.0;
  
  Serial.print("✓ Pitch Offset: "); Serial.println(pitchOffset, 2);
  Serial.print("✓ Roll Offset: "); Serial.println(rollOffset, 2);
  Serial.println("Calibration COMPLETE!\n");
}

void initMPU6050() {
  Wire.begin(21, 22);  // SDA=21, SCL=22
  Wire.setClock(400000);  // 400kHz I2C speed
  delay(100);
  
  // Wake up MPU6050
  Wire.beginTransmission(MPU);
  Wire.write(0x6B);  // PWR_MGMT_1 register
  Wire.write(0);     // Set to 0 to wake up
  byte error = Wire.endTransmission(true);
  
  if (error == 0) {
    Serial.println("✓ MPU6050 initialized at 0x68\n");
  } else {
    Serial.println("❌ MPU6050 initialization FAILED!");
    Serial.println("Check wiring and reset ESP32");
    while(1) delay(1000);
  }
  
  delay(100);
  calibrateMPU();
}

// ========== GESTURE PROCESSING ==========
void processGesture() {
  readMPU6050();
  
  // Reset values
  myData.direction = 0;
  myData.turnIntensity = 0;
  currentSpeed = 0;
  
  // ===== FORWARD/BACKWARD CONTROL =====
  if (pitchAngle > PITCH_DEADZONE) {
    // Hand tilted FORWARD
    myData.direction = 1;
    float speedFactor = min(abs(pitchAngle) / 45.0, 1.0);
    currentSpeed = MIN_SPEED + (int)((MAX_SPEED - MIN_SPEED) * speedFactor);
    
  } else if (pitchAngle < -PITCH_DEADZONE) {
    // Hand tilted BACKWARD
    myData.direction = 2;
    float speedFactor = min(abs(pitchAngle) / 45.0, 1.0);
    currentSpeed = MIN_SPEED + (int)((MAX_SPEED - MIN_SPEED) * speedFactor);
  }
  
  // ===== LEFT/RIGHT CONTROL =====
  // Only process turns if we have speed (car is moving)
  if (abs(rollAngle) > ROLL_DEADZONE && currentSpeed > 0) {
    myData.turnIntensity = min((int)(abs(rollAngle) / 45.0 * 100), 100);
    
    if (rollAngle > 0) {
      // Tilted RIGHT
      if (myData.direction == 1) {
        myData.direction = 4;  // Turn right while moving forward
      } else if (myData.direction == 2) {
        myData.direction = 3;  // Turn right while moving backward (inverted)
      }
    } else {
      // Tilted LEFT
      if (myData.direction == 1) {
        myData.direction = 3;  // Turn left while moving forward
      } else if (myData.direction == 2) {
        myData.direction = 4;  // Turn left while moving backward (inverted)
      }
    }
  }
  
  myData.speed = currentSpeed;
}

// ========== SETUP ==========
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n========================================");
  Serial.println("===  GESTURE CONTROLLER TRANSMITTER  ===");
  Serial.println("========================================\n");
  
  // Initialize MPU6050
  initMPU6050();
  
  // Set WiFi mode
  WiFi.mode(WIFI_STA);
  Serial.print("MAC Address: ");
  Serial.println(WiFi.macAddress());
  
  // Initialize ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW initialization FAILED!");
    return;
  }
  
  // Register peer
  esp_now_peer_info_t peerInfo;
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, receiverAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERROR: Failed to add peer!");
    return;
  }
  
  Serial.println("========================================");
  Serial.println("Transmitter READY - Tilt to control!");
  Serial.println("========================================\n");
  Serial.println("Controls:");
  Serial.println("  Tilt FORWARD → Car moves forward (speed increases with angle)");
  Serial.println("  Tilt BACKWARD → Car moves backward (speed increases with angle)");
  Serial.println("  Tilt LEFT → Car turns left");
  Serial.println("  Tilt RIGHT → Car turns right");
  Serial.println("  FLAT → Car stops\n");
  
  delay(1000);
}

// ========== LOOP ==========
void loop() {
  if (millis() - lastUpdate >= UPDATE_INTERVAL) {
    lastUpdate = millis();
    
    processGesture();
    
    // Send data via ESP-NOW
    esp_err_t result = esp_now_send(receiverAddress, (uint8_t*)&myData, sizeof(myData));
    
    // Compact debug output
    Serial.print(result == ESP_OK ? "✓ " : "✗ ");
    Serial.print("P:");
    Serial.print(pitchAngle, 1);
    Serial.print(" R:");
    Serial.print(rollAngle, 1);
    Serial.print(" | Dir:");
    Serial.print(myData.direction);
    Serial.print(" Spd:");
    Serial.print(myData.speed);
    Serial.print(" Turn:");
    Serial.println(myData.turnIntensity);
  }
  
  delay(10);
}