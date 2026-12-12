#include <Arduino.h>
#include <Wire.h>
#include <SHT4x.h>
#include <GxEPD2_BW.h>
#include <Fonts/FreeSerif18pt7b.h>
#include <Fonts/FreeSerif12pt7b.h>
#include <esp_sleep.h>
#include <esp_attr.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>

// RTC memory persists across deep sleep cycles (high power draw during normal operation)
RTC_DATA_ATTR bool showHumidity = false;

// Pin definitions
#define BUTTON_PIN GPIO_NUM_1    // D0: RTC-capable GPIO for wake interrupt
#define SDA_PIN GPIO_NUM_5       // D4: I2C data (SHT40)
#define SCL_PIN GPIO_NUM_6       // D5: I2C clock (SHT40)
#define BUSY_PIN GPIO_NUM_2      // D1: e-Paper busy
#define RST_PIN GPIO_NUM_3       // D2: e-Paper reset
#define DC_PIN GPIO_NUM_4        // D3: e-Paper data/command
#define CS_PIN GPIO_NUM_44       // D7: e-Paper chip select
#define CLK_PIN GPIO_NUM_7       // D8: e-Paper clock
#define DIN_PIN GPIO_NUM_9       // D10: e-Paper MOSI

// Display and sensor objects
// Using GxEPD2_290 for 2.9" black/white e-paper
GxEPD2_BW<GxEPD2_290, GxEPD2_290::HEIGHT> display(
    GxEPD2_290(CS_PIN, DC_PIN, RST_PIN, BUSY_PIN));
SHT4x sht4;

// Forward declarations
void initSensor();
void readSensorData(float &temp, float &humidity);
void drawTemperatureDisplay(float tempC);
void drawHumidityDisplay(float humidity);
void setupSleep();
void handleButtonWake();

void setup() {
  Serial.begin(115200);
  delay(100);
  
  Serial.println("\n\n=== E-Paper Thermometer/Hygrometer Starting ===");
  
  // Initialize I2C and sensor
  Wire.begin(SDA_PIN, SCL_PIN);
  initSensor();
  
  // Initialize e-paper display
  display.init(115200, true, 2, false);
  display.setRotation(1); // Rotate to vertical orientation
  
  // Check wake-up cause
  esp_sleep_wakeup_cause_t wakeup_cause = esp_sleep_get_wakeup_cause();
  
  if (wakeup_cause == ESP_SLEEP_WAKEUP_EXT0) {
    Serial.println("Woke up by button press");
    showHumidity = !showHumidity;
    Serial.printf("Toggle display mode: %s\n", showHumidity ? "Humidity" : "Temperature");
  } else if (wakeup_cause == ESP_SLEEP_WAKEUP_TIMER) {
    Serial.println("Woke up by timer (15 min interval)");
  } else {
    Serial.println("Cold boot or unknown wake cause");
  }
  
  // Read sensor data
  float tempC = 0.0f;
  float humidity = 0.0f;
  readSensorData(tempC, humidity);
  
  Serial.printf("Temperature: %.2f°C\n", tempC);
  Serial.printf("Humidity: %.2f%%\n", humidity);
  
  // Update display based on mode
  if (showHumidity) {
    drawHumidityDisplay(humidity);
  } else {
    drawTemperatureDisplay(tempC);
  }
  
  // Put display into hibernate mode (lowest power state)
  display.hibernate();
  
  // Configure deep sleep
  setupSleep();
  
  // Enter deep sleep
  Serial.println("Entering deep sleep for 15 minutes...");
  delay(100);
  esp_deep_sleep_start();
}

void loop() {
  // Never reached - ESP32 is in deep sleep after setup()
}

void initSensor() {
  if (!sht4.begin()) {
    Serial.println("ERROR: Could not find SHT40 sensor!");
    while (1) delay(1);
  }
  
  Serial.println("SHT40 sensor initialized successfully");
}

void readSensorData(float &temp, float &humidity) {
  // Perform single-shot measurement
  sht4.read();
  
  // Extract values (SHT4x returns in Celsius)
  temp = sht4.getTemperature();
  humidity = sht4.getHumidity();
}

void drawTemperatureDisplay(float tempC) {
  // Convert Celsius to Fahrenheit
  float tempF = (tempC * 9.0f / 5.0f) + 32.0f;
  
  display.setFullWindow();
  display.firstPage();
  
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);
    
    // Set font and draw title
    display.setFont(&FreeSerif12pt7b);
    display.setCursor(10, 20);
    display.println("TEMPERATURE");
    
    // Set large font for temperature value
    display.setFont(&FreeSerif18pt7b);
    
    // Draw Fahrenheit value and scale on the left
    display.setCursor(5, 55);
    display.printf("%.1f", tempF);
    display.setCursor(70, 55);
    display.println("F");
    
    // Draw Celsius value and scale on the right
    display.setCursor(150, 55);
    display.printf("%.1f", tempC);
    display.setCursor(215, 55);
    display.println("C");
    
    // Draw Fahrenheit scale (32-104°F = 0-40°C typical indoor range)
    display.setFont(&FreeSerif12pt7b);
    
    // Left side: Fahrenheit scale (32-104°F)
    int scaleHeight = 60;
    int scaleX = 30;
    int scaleStartY = 70;
    
    // Scale markings at 32°F (top), 68°F (middle), 104°F (bottom)
    display.drawLine(scaleX - 5, scaleStartY, scaleX + 5, scaleStartY, GxEPD_BLACK);
    display.setCursor(scaleX + 10, scaleStartY + 4);
    display.println("32F");
    
    display.drawLine(scaleX - 5, scaleStartY + scaleHeight / 2, scaleX + 5, scaleStartY + scaleHeight / 2, GxEPD_BLACK);
    display.setCursor(scaleX + 10, scaleStartY + scaleHeight / 2 + 4);
    display.println("68F");
    
    display.drawLine(scaleX - 5, scaleStartY + scaleHeight, scaleX + 5, scaleStartY + scaleHeight, GxEPD_BLACK);
    display.setCursor(scaleX + 10, scaleStartY + scaleHeight + 4);
    display.println("104F");
    
    // Central bar (temperature indicator in red - will show as dark on 3-color display)
    // Map temperature to vertical position (32-104°F)
    if (tempF < 32) tempF = 32;
    if (tempF > 104) tempF = 104;
    
    int barPosition = scaleStartY + (int)((tempF - 32.0f) / 72.0f * scaleHeight);
    
    // Draw vertical indicator bar (5 pixels wide, centered)
    int barWidth = 8;
    int barLeft = scaleX - barWidth / 2;
    display.fillRect(barLeft, barPosition - 3, barWidth, 6, GxEPD_BLACK);
    
    // Right side: Celsius scale (0-40°C)
    int scaleX2 = 220;
    display.drawLine(scaleX2 - 5, scaleStartY, scaleX2 + 5, scaleStartY, GxEPD_BLACK);
    display.setCursor(scaleX2 - 50, scaleStartY + 4);
    display.println("0C");
    
    display.drawLine(scaleX2 - 5, scaleStartY + scaleHeight / 2, scaleX2 + 5, scaleStartY + scaleHeight / 2, GxEPD_BLACK);
    display.setCursor(scaleX2 - 55, scaleStartY + scaleHeight / 2 + 4);
    display.println("20C");
    
    display.drawLine(scaleX2 - 5, scaleStartY + scaleHeight, scaleX2 + 5, scaleStartY + scaleHeight, GxEPD_BLACK);
    display.setCursor(scaleX2 - 55, scaleStartY + scaleHeight + 4);
    display.println("40C");
    
    // Map Celsius to vertical position
    int barPosition2;
    if (tempC < 0) {
      barPosition2 = scaleStartY;
    } else if (tempC > 40) {
      barPosition2 = scaleStartY + scaleHeight;
    } else {
      barPosition2 = scaleStartY + (int)(tempC / 40.0f * scaleHeight);
    }
    
    // Draw vertical indicator bar on right side
    int barLeft2 = scaleX2 - barWidth / 2;
    display.fillRect(barLeft2, barPosition2 - 3, barWidth, 6, GxEPD_BLACK);
    
  } while (display.nextPage());
}

void drawHumidityDisplay(float humidity) {
  display.setFullWindow();
  display.firstPage();
  
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);
    
    // Title
    display.setFont(&FreeSerif12pt7b);
    display.setCursor(10, 20);
    display.println("HUMIDITY");
    
    // Large humidity value
    display.setFont(&FreeSerif18pt7b);
    display.setCursor(60, 55);
    display.printf("%.1f", humidity);
    display.setCursor(160, 55);
    display.println("%");
    
    // Humidity scale (0-100%)
    int scaleHeight = 60;
    int scaleX = 120;
    int scaleStartY = 70;
    
    display.setFont(&FreeSerif12pt7b);
    
    // Scale markings at 0%, 50%, 100%
    display.drawLine(scaleX - 5, scaleStartY, scaleX + 5, scaleStartY, GxEPD_BLACK);
    display.setCursor(scaleX + 10, scaleStartY + 4);
    display.println("0%");
    
    display.drawLine(scaleX - 5, scaleStartY + scaleHeight / 2, scaleX + 5, scaleStartY + scaleHeight / 2, GxEPD_BLACK);
    display.setCursor(scaleX + 10, scaleStartY + scaleHeight / 2 + 4);
    display.println("50%");
    
    display.drawLine(scaleX - 5, scaleStartY + scaleHeight, scaleX + 5, scaleStartY + scaleHeight, GxEPD_BLACK);
    display.setCursor(scaleX + 10, scaleStartY + scaleHeight + 4);
    display.println("100%");
    
    // Central bar (humidity indicator - black to distinguish from temperature mode)
    if (humidity < 0) humidity = 0;
    if (humidity > 100) humidity = 100;
    
    int barPosition = scaleStartY + (int)((100.0f - humidity) / 100.0f * scaleHeight);
    
    // Draw vertical indicator bar (8 pixels wide, centered)
    int barWidth = 8;
    int barLeft = scaleX - barWidth / 2;
    display.fillRect(barLeft, barPosition - 3, barWidth, 6, GxEPD_BLACK);
    
  } while (display.nextPage());
}

void setupSleep() {
  // Configure RTC GPIO for button wake-up
  // Enable RTC pull-up on button pin, disable pull-down
  rtc_gpio_init(BUTTON_PIN);
  rtc_gpio_set_direction(BUTTON_PIN, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pullup_en(BUTTON_PIN);
  rtc_gpio_pulldown_dis(BUTTON_PIN);
  
  // Enable external interrupt on GPIO1 (active-low)
  esp_sleep_enable_ext0_wakeup(BUTTON_PIN, 0);
  
  // Enable timer wake-up for 15 minutes (900 seconds)
  esp_sleep_enable_timer_wakeup(15ULL * 60ULL * 1000000ULL);
}
