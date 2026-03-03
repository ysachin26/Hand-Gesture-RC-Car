// ===== RECEIVER - ESP32 Arduino 3.x Compatible =====
#include <esp_now.h>
#include <WiFi.h>

// MOTOR DRIVER 1 PINS (Front Motors)
#define PWMA_1 25   // Front Left PWM
#define AIN1_1 26   // Front Left Direction 1
#define AIN2_1 27   // Front Left Direction 2
#define PWMB_1 14   // Front Right PWM
#define BIN1_1 18   // Front Right Direction 1
#define BIN2_1 19   // Front Right Direction 2
#define STBY_1 15   // Standby Driver 1

// MOTOR DRIVER 2 PINS (Rear Motors)
#define PWMA_2 32   // Rear Left PWM
#define AIN1_2 33   // Rear Left Direction 1
#define AIN2_2 21   // Rear Left Direction 2
#define PWMB_2 16   // Rear Right PWM
#define BIN1_2 17   // Rear Right Direction 1
#define BIN2_2 23   // Rear Right Direction 2
#define STBY_2 22   // Standby Driver 2

// PWM Settings
const int PWM_FREQ = 20000;      // 20kHz
const int PWM_RESOLUTION = 8;    // 8-bit (0-255)

// Data Structure
typedef struct struct_message {
  int speed;
  int direction;
  int turnIntensity;
} struct_message;

struct_message receivedData;

// Safety timeout
unsigned long lastReceived = 0;
const unsigned long TIMEOUT = 500;

// Function declarations
void stopMotors();
void controlMotors();

// ========== ESP-NOW CALLBACK ==========
void OnDataRecv(const esp_now_recv_info_t* info, const uint8_t* incomingData, int len) {
  Serial.println("*** PACKET RECEIVED ***");
  
  if (len == sizeof(receivedData)) {
    memcpy(&receivedData, incomingData, sizeof(receivedData));
    lastReceived = millis();
    
    // Enable motor drivers
    digitalWrite(STBY_1, HIGH);
    digitalWrite(STBY_2, HIGH);
    
    Serial.print("Dir: "); Serial.print(receivedData.direction);
    Serial.print(" | Speed: "); Serial.print(receivedData.speed);
    Serial.print(" | Turn: "); Serial.println(receivedData.turnIntensity);
    
    controlMotors();
  } else {
    Serial.print("ERROR: Bad packet length: "); Serial.println(len);
  }
}

// ========== MOTOR SETUP ==========
void setupMotors() {
  // Configure PWM for ESP32 Arduino 3.x using ledcAttach()
  // Format: ledcAttach(pin, freq, resolution)
  ledcAttach(PWMA_1, PWM_FREQ, PWM_RESOLUTION);  // Front Left
  ledcAttach(PWMB_1, PWM_FREQ, PWM_RESOLUTION);  // Front Right
  ledcAttach(PWMA_2, PWM_FREQ, PWM_RESOLUTION);  // Rear Left
  ledcAttach(PWMB_2, PWM_FREQ, PWM_RESOLUTION);  // Rear Right
  
  // Direction pins as outputs
  pinMode(AIN1_1, OUTPUT); pinMode(AIN2_1, OUTPUT);
  pinMode(BIN1_1, OUTPUT); pinMode(BIN2_1, OUTPUT);
  pinMode(AIN1_2, OUTPUT); pinMode(AIN2_2, OUTPUT);
  pinMode(BIN1_2, OUTPUT); pinMode(BIN2_2, OUTPUT);
  
  // Standby pins as outputs
  pinMode(STBY_1, OUTPUT);
  pinMode(STBY_2, OUTPUT);
  
  // Enable both drivers
  digitalWrite(STBY_1, HIGH);
  digitalWrite(STBY_2, HIGH);
  
  stopMotors();
  Serial.println("Motors initialized with PWM");
}

// ========== MOTOR CONTROL FUNCTIONS ==========
void setMotor(int motorNum, int speed, bool forward) {
  speed = constrain(speed, 0, 255);
  
  switch (motorNum) {
    case 1:  // Front Left
      digitalWrite(AIN1_1, forward ? HIGH : LOW);
      digitalWrite(AIN2_1, forward ? LOW : HIGH);
      ledcWrite(PWMA_1, speed);  // Direct pin write in Arduino 3.x
      break;
      
    case 2:  // Front Right
      digitalWrite(BIN1_1, forward ? HIGH : LOW);
      digitalWrite(BIN2_1, forward ? LOW : HIGH);
      ledcWrite(PWMB_1, speed);
      break;
      
    case 3:  // Rear Left
      digitalWrite(AIN1_2, forward ? HIGH : LOW);
      digitalWrite(AIN2_2, forward ? LOW : HIGH);
      ledcWrite(PWMA_2, speed);
      break;
      
    case 4:  // Rear Right
      digitalWrite(BIN1_2, forward ? HIGH : LOW);
      digitalWrite(BIN2_2, forward ? LOW : HIGH);
      ledcWrite(PWMB_2, speed);
      break;
  }
}

void stopMotors() {
  setMotor(1, 0, true);
  setMotor(2, 0, true);
  setMotor(3, 0, true);
  setMotor(4, 0, true);
  Serial.println("Motors STOPPED");
}

void moveForward(int s) {
  Serial.print("Moving FORWARD at speed: "); Serial.println(s);
  setMotor(1, s, true);
  setMotor(2, s, true);
  setMotor(3, s, true);
  setMotor(4, s, true);
}

void moveBackward(int s) {
  Serial.print("Moving BACKWARD at speed: "); Serial.println(s);
  setMotor(1, s, false);
  setMotor(2, s, false);
  setMotor(3, s, false);
  setMotor(4, s, false);
}

void turnLeft(int s, int k) {
  int outerSpeed = s;
  int innerSpeed = map(k, 0, 100, s, 0);
  Serial.print("Turn LEFT - Speed: "); Serial.print(s); 
  Serial.print(" | Intensity: "); Serial.println(k);
  
  setMotor(1, innerSpeed, true);  // FL slower
  setMotor(2, outerSpeed, true);  // FR faster
  setMotor(3, innerSpeed, true);  // RL slower
  setMotor(4, outerSpeed, true);  // RR faster
}

void turnRight(int s, int k) {
  int outerSpeed = s;
  int innerSpeed = map(k, 0, 100, s, 0);
  Serial.print("Turn RIGHT - Speed: "); Serial.print(s); 
  Serial.print(" | Intensity: "); Serial.println(k);
  
  setMotor(1, outerSpeed, true);  // FL faster
  setMotor(2, innerSpeed, true);  // FR slower
  setMotor(3, outerSpeed, true);  // RL faster
  setMotor(4, innerSpeed, true);  // RR slower
}

void controlMotors() {
  int s = receivedData.speed;
  int d = receivedData.direction;
  int k = receivedData.turnIntensity;
  
  // Safety check: If speed is 0, always stop regardless of direction
  if (s == 0) {
    Serial.println("Command: STOP (speed=0)");
    stopMotors();
    return;
  }
  
  switch (d) {
    case 0:  // STOP
      Serial.println("Command: STOP");
      stopMotors();
      break;
      
    case 1:  // FORWARD
      moveForward(s);
      break;
      
    case 2:  // BACKWARD
      moveBackward(s);
      break;
      
    case 3:  // LEFT TURN
      Serial.print("Command: LEFT TURN | ");
      turnLeft(s, k);
      break;
      
    case 4:  // RIGHT TURN
      Serial.print("Command: RIGHT TURN | ");
      turnRight(s, k);
      break;
      
    default:
      Serial.println("Unknown direction!");
      stopMotors();
      break;
  }
}

// ========== SETUP ==========
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n========================================");
  Serial.println("===  RC CAR RECEIVER - READY  ===");
  Serial.println("========================================");
  
  // Set WiFi mode
  WiFi.mode(WIFI_STA);
  Serial.print("MAC Address: ");
  Serial.println(WiFi.macAddress());
  
  // Initialize motors
  setupMotors();
  
  // Motor test sequence
  Serial.println("\n*** MOTOR TEST STARTING ***");
  Serial.println("Testing forward movement...");
  moveForward(150);
  delay(2000);
  stopMotors();
  delay(500);
  Serial.println("*** MOTOR TEST COMPLETE ***\n");
  
  // Initialize ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW initialization FAILED!");
    return;
  }
  
  // Register receive callback
  esp_now_register_recv_cb(OnDataRecv);
  
  Serial.println("========================================");
  Serial.println("Receiver is READY - waiting for commands...");
  Serial.println("========================================\n");
}

// ========== LOOP ==========
void loop() {
  // Safety timeout - stop motors if no signal
  if (millis() - lastReceived > TIMEOUT && lastReceived > 0) {
    stopMotors();
    lastReceived = 0;  // Reset to avoid repeated stop messages
    Serial.println("⚠️ TIMEOUT - No signal received!");
  }
  
  delay(10);
}