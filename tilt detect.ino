#include <WiFi.h>
#include <HTTPClient.h>

// Hardware Connections
const int X_PIN = 34;       // Steering axis (GPIO34)
const int LED_PIN = 12;      // Onboard LED (GPIO2)
const int BUZZER_PIN = 25;  // Optional buzzer (GPIO25)


// WiFi Credentials
const char* ssid = "guna";
const char* password = "1234567899";

// Google Script
const char* googleScriptURL = "https://script.google.com/macros/s/AKfycbwBWNrIMsW5X-3pw90bHlMlHoWviFSFrR7ImtLg9VmDLJq3grhEVK-1KUEbmCH5qzO0/exec";

// Vehicle Details
const String busNumber = "APxtz";
const String driverID = "idxyz";

// Steering Calibration
struct Calibration {
  int centerX;
  float sensitivity;
} calib = {1892, 0.5};

// Alert Threshold
const float HARSH_TURN_THRESHOLD = 0.7f;  // Adjust sensitivity here
const unsigned long DEBOUNCE_TIME = 200;  // 200ms between detections

unsigned long lastDetectionTime = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  analogReadResolution(12);  // 12-bit ADC resolution

  connectWiFi();
  calibrateSteering();
  Serial.println("System Ready - Monitoring for Harsh Turns...");
}

void loop() {
  float currentForce = readSteeringForce();
  
  // Detect harsh turns with debounce
  if (millis() - lastDetectionTime > DEBOUNCE_TIME && 
      abs(currentForce) > HARSH_TURN_THRESHOLD) {
    triggerAlert(currentForce);
    lastDetectionTime = millis();
  }
  
  delay(50);  // Sample at 20Hz
}

// ========== ALERT HANDLING ==========
void triggerAlert(float force) {
  String direction = force > 0 ? "RIGHT" : "LEFT";
  String timestamp = getTimestamp();
  
  Serial.printf("[ALERT] Harsh %s turn detected at %s (Force: %.2f)\n", 
               direction.c_str(), timestamp.c_str(), abs(force));

  // Visual/Audible alert pattern (3 quick blips)
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_PIN, HIGH);
    if (BUZZER_PIN != -1) digitalWrite(BUZZER_PIN, HIGH);
    delay(200);  // LED/buzzer ON time
    digitalWrite(LED_PIN, LOW);
    if (BUZZER_PIN != -1) digitalWrite(BUZZER_PIN, LOW);
    delay(150);  // OFF time between blips
  }

  // Log to Google Sheets
  if (WiFi.status() == WL_CONNECTED) {
    sendToGoogleSheets(timestamp, direction, abs(force));
  }
}

// ========== SENSOR FUNCTIONS ==========
float readSteeringForce() {
  int rawValue = analogRead(X_PIN);
  // Convert to g-force (adjust calibration as needed)
  return (rawValue - calib.centerX) * (3.3/4095.0) / calib.sensitivity;
}

void calibrateSteering() {
  Serial.println("Calibrating steering... (Keep wheel centered)");
  long sum = 0;
  for(int i = 0; i < 100; i++) {
    sum += analogRead(X_PIN);
    delay(10);
  }
  calib.centerX = sum / 100;
  Serial.printf("Calibration complete. Neutral position: %d\n", calib.centerX);
}

// ========== WIFI & DATA LOGGING ==========
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  
  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);
  
  unsigned long timeout = millis() + 10000;  // 10s timeout
  while (WiFi.status() != WL_CONNECTED && millis() < timeout) {
    delay(500);
    Serial.print(".");
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nWiFi connection failed!");
  }
}

void sendToGoogleSheets(String timestamp, String direction, float force) {
  HTTPClient http;
  http.begin(googleScriptURL);
  http.addHeader("Content-Type", "application/json");

  String payload = String("{") +
                   "\"busNumber\":\"" + busNumber + "\"," +
                   "\"driverID\":\"" + driverID + "\"," +
                   "\"timestamp\":\"" + timestamp + "\"," +
                   "\"direction\":\"" + direction + "\"," +
                   "\"force\":" + String(force, 2) +
                   "}";

  int httpCode = http.POST(payload);
  
  if (httpCode == HTTP_CODE_OK) {
    Serial.println("Alert logged to Google Sheets");
  } else {
    Serial.printf("Failed to log alert. HTTP error: %d\n", httpCode);
  }
  http.end();
}

// ========== UTILITIES ==========
String getTimestamp() {
  // For production, use NTP or RTC instead of millis()
  unsigned long totalSeconds = millis() / 1000;
  int hours = (totalSeconds / 3600) % 24;
  int minutes = (totalSeconds / 60) % 60;
  int seconds = totalSeconds % 60;
  
  char buffer[9];
  sprintf(buffer, "%02d:%02d:%02d", hours, minutes, seconds);
  return String(buffer);
}
