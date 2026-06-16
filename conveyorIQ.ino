#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h> 
#include "time.h" 

// --- Pins ---
#define IR_SENSOR 19    
#define TRIG 27         
#define ECHO 18         
#define LED 4 
#define RESET_BTN 32    

// --- OLED Settings ---
#define SCREEN_WIDTH 128 
#define SCREEN_HEIGHT 64 
#define OLED_RESET    -1 
#define SCREEN_ADDRESS 0x3C 
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// --- Credentials ---
const char* ssid = "wifi_SSID";          
const char* password = "wifi_PASSWORD";
const char* mqtt_server = "adafruit";
const char* adafruit_username = "username";
const char* adafruit_key = "key"; 

// --- Cloud Feeds ---
const char* topic_shift = "topic"; 
const char* topic_total = "topic"; 

WiFiClient espClient;
PubSubClient client(espClient);
Preferences preferences; 

// --- NTP Time Settings (IST) ---
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 19800; // IST is UTC + 5:30 (19800 seconds)
const int   daylightOffset_sec = 0;
int lastDay = -1; // Used to track when the day changes

// --- Shared Variables ---
volatile int shiftCount = 0;      
volatile int totalCount = 0;
volatile bool isWiFiConnected = false; 

// --- Sensor Settings & Timers ---
int ultrasonicThreshold = 65; 
bool isSystemOccupied = false; 

unsigned long detectStartTime = 0;
unsigned long clearStartTime = 0;
const int DETECT_DELAY = 50;  
const int CLEAR_DELAY = 250;  

// --- Reset Button Variables ---
unsigned long buttonPressTime = 0;
bool isButtonBeingPressed = false;
bool shiftResetDone = false;
bool totalResetDone = false;

TaskHandle_t NetworkTask;

// --- OLED Display Function ---
void updateScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("WiFi");
  if (isWiFiConnected) {
    display.fillRect(28, 0, 8, 8, SSD1306_WHITE); 
  } else {
    display.drawRect(28, 0, 8, 8, SSD1306_WHITE); 
  }
  display.setCursor(65, 0);
  display.print("RUNNING");
  display.drawLine(0, 12, 128, 12, SSD1306_WHITE); 

  display.setTextSize(1);
  display.setCursor(0, 16);
  display.print("SHIFT COUNT:");

  display.setTextSize(3); 
  if(shiftCount < 10) display.setCursor(55, 28);
  else if(shiftCount < 100) display.setCursor(45, 28);
  else if(shiftCount < 1000) display.setCursor(35, 28);
  else display.setCursor(15, 28);
  display.print(shiftCount);

  display.setTextSize(1);
  display.setCursor(0, 55);
  display.print("TOTAL DAY: ");
  display.print(totalCount);

  display.display(); 
}

// ====================================================================
// CORE 0: Background Network & Time Task
// ====================================================================
void networkTaskCode(void * parameter) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  client.setServer(mqtt_server, 1883);
  unsigned long lastPublishTime = 0;
  int lastPublishedShift = shiftCount; 
  int lastPublishedTotal = totalCount;
  bool timeConfigured = false;

  for(;;) {
    isWiFiConnected = (WiFi.status() == WL_CONNECTED);

    // NEW: Sync Time once Wi-Fi connects
    if (isWiFiConnected && !timeConfigured) {
      configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
      timeConfigured = true;
      Serial.println("Time synced via NTP");
    }

    if (isWiFiConnected && !client.connected()) {
      String clientId = "ESP32-Fusion-" + String(random(0xffff), HEX);
      client.connect(clientId.c_str(), adafruit_username, adafruit_key);
    }
    
    if(client.connected()) {
      client.loop(); 
    }

    if (millis() - lastPublishTime >= 2000) {
      if (client.connected()) {
        if (shiftCount != lastPublishedShift) {
          client.publish(topic_shift, String(shiftCount).c_str());
          lastPublishedShift = shiftCount;
        }
        if (totalCount != lastPublishedTotal) {
          client.publish(topic_total, String(totalCount).c_str());
          lastPublishedTotal = totalCount;
        }
        lastPublishTime = millis();
      }
    }
    vTaskDelay(50 / portTICK_PERIOD_MS); 
  }
}

// ====================================================================
// SETUP
// ====================================================================
void setup() {
  Serial.begin(115200);
  
  preferences.begin("conveyor", false); 
  shiftCount = preferences.getInt("shift", 0); 
  totalCount = preferences.getInt("total", 0); 
/*// --- ADD THESE TWO TEMPORARY LINES ---
  totalCount = 34; 
  preferences.putInt("total", 34); 
  // -------------------------------------
*/
  pinMode(IR_SENSOR, INPUT_PULLUP);
  pinMode(RESET_BTN, INPUT_PULLUP); 
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(LED, OUTPUT);

  Wire.begin(21, 22); 
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) { 
    for(;;); 
  }
  
  updateScreen();
  xTaskCreatePinnedToCore(networkTaskCode, "NetTask", 10000, NULL, 1, &NetworkTask, 0);
}

// ====================================================================
// CORE 1: Anti-Bounce Sensor Logic & Real-Time Monitoring
// ====================================================================
void loop() {
  // --- 1. OLED Wi-Fi Auto-Update ---
  static bool lastDisplayedWiFiState = false;
  if (isWiFiConnected != lastDisplayedWiFiState) {
    lastDisplayedWiFiState = isWiFiConnected;
    updateScreen(); 
  }

  // --- NEW: 2. Automatic Midnight Reset Check ---
  static unsigned long lastTimeCheck = 0;
  if (millis() - lastTimeCheck > 1000) { // Only check the clock once per second
    lastTimeCheck = millis();
    struct tm timeinfo;
    
    // Grab the current time (0 timeout ensures it never slows down the sensors)
    if (getLocalTime(&timeinfo, 0)) { 
      if (lastDay == -1) {
        lastDay = timeinfo.tm_mday; // Set the starting day when it first boots
      } 
      // If the calendar day has changed (Midnight struck)
      else if (lastDay != timeinfo.tm_mday) {
        totalCount = 0;
        shiftCount = 0;
        
        preferences.putInt("total", 0);
        preferences.putInt("shift", 0);
        
        lastDay = timeinfo.tm_mday; // Update to the new day
        updateScreen(); 
        Serial.println("--- MIDNIGHT RESET COMPLETE ---");
      }
    }
  }

  // --- 3. Physical Reset Button Logic ---
  if (digitalRead(RESET_BTN) == LOW) { 
    if (!isButtonBeingPressed) {
      isButtonBeingPressed = true;
      buttonPressTime = millis(); 
      shiftResetDone = false;
      totalResetDone = false;
    } 
    
    unsigned long holdDuration = millis() - buttonPressTime;

    if (holdDuration > 6000 && !totalResetDone) {
      totalCount = 0;
      shiftCount = 0;
      preferences.putInt("total", 0);
      preferences.putInt("shift", 0);
      totalResetDone = true;
      updateScreen(); 
    }
    else if (holdDuration > 2000 && !shiftResetDone && !totalResetDone) {
      shiftCount = 0;
      preferences.putInt("shift", 0);
      shiftResetDone = true;
      updateScreen(); 
    }
  } else { 
    isButtonBeingPressed = false; 
    shiftResetDone = false;
    totalResetDone = false;
  }

  // --- 4. Read Sensors ---
  bool irDetected = (digitalRead(IR_SENSOR) == LOW); 

  digitalWrite(TRIG, LOW); delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long duration = pulseIn(ECHO, HIGH, 30000);
  float distance = (duration == 0) ? 999 : (duration * 0.034 / 2);
  bool ultraDetected = (distance < ultrasonicThreshold && distance > 2);

  bool currentlyDetected = (irDetected || ultraDetected);

  // --- 5. Stabilized Counting Logic ---
  if (currentlyDetected) {
    clearStartTime = millis(); 
    
    if (!isSystemOccupied) { 
      if (millis() - detectStartTime > DETECT_DELAY) {
        isSystemOccupied = true;   
        digitalWrite(LED, HIGH);  
        
        shiftCount++;            
        totalCount++;

        preferences.putInt("shift", shiftCount);
        preferences.putInt("total", totalCount);
        
        updateScreen(); 
      }
    }
  } 
  else {
    detectStartTime = millis(); 
    
    if (isSystemOccupied) {
      if (millis() - clearStartTime > CLEAR_DELAY) {
        isSystemOccupied = false;  
        digitalWrite(LED, LOW);   
      }
    }
  }

  delay(20); 
}