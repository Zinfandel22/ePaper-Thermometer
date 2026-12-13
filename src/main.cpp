#include <Arduino.h>
#include <Wire.h>
#include <SHT4x.h>
#include <GxEPD2_3C.h>
#include <Fonts/FreeMonoBold9pt7b.h>
#include <math.h>
#include <esp_sleep.h>
#include <esp_attr.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>

// RTC memory persists across deep sleep cycles (high power draw during normal operation)
RTC_DATA_ATTR bool showHumidity = false;
RTC_DATA_ATTR bool hasDisplayedTemperature = false;
RTC_DATA_ATTR float lastDisplayedTempF = 0.0f;

// Pin definitions
#define BATTERY_PIN GPIO_NUM_1 // D0: battery divider midpoint
#define BUTTON_PIN GPIO_NUM_8 // D9: RTC-capable GPIO for wake interrupt
#define SDA_PIN GPIO_NUM_5    // D4: I2C data (SHT40)
#define SCL_PIN GPIO_NUM_6    // D5: I2C clock (SHT40)
#define BUSY_PIN GPIO_NUM_2   // D1: e-Paper busy
#define RST_PIN GPIO_NUM_3    // D2: e-Paper reset
#define DC_PIN GPIO_NUM_4     // D3: e-Paper data/command
#define CS_PIN GPIO_NUM_44    // D7: e-Paper chip select
#define CLK_PIN GPIO_NUM_7    // D8: e-Paper clock
#define DIN_PIN GPIO_NUM_9    // D10: e-Paper MOSI

constexpr float tempScaleMinF = 0.0f;
constexpr float tempScaleMaxF = 120.0f;
bool sensorOk = false;

// Display and sensor objects
// WeAct 2.9" red/black/white e-paper, SSD1680 controller
GxEPD2_3C<GxEPD2_290_C90c, GxEPD2_290_C90c::HEIGHT> display(
    GxEPD2_290_C90c(CS_PIN, DC_PIN, RST_PIN, BUSY_PIN));
SHT4x sht4;

// Forward declarations
void initSensor();
bool readSensorData(float &temp, float &humidity);
int readBatteryPercent();
void drawCenteredText(const char *text, int16_t y);
void drawScaleBar(float value, float minimum, float maximum);
void drawTemperatureDisplay(float tempC, int batteryPercent);
void drawHumidityDisplay(float humidity, int batteryPercent);
void setupSleep();
void handleButtonWake();

void setup()
{
  Serial.begin(115200);
  delay(100);
  if (Serial.isPlugged())
  {
    const unsigned long waitStart = millis();
    while (!Serial && millis() - waitStart < 3000)
    {
      delay(10);
    }
  }

  Serial.println("\n\n=== E-Paper Thermometer/Hygrometer Starting ===");

  // Initialize I2C and sensor
  Wire.begin(SDA_PIN, SCL_PIN);
  initSensor();

  // Check wake-up cause
  uint32_t wakeup_causes = esp_sleep_get_wakeup_causes();
  bool buttonWake = wakeup_causes & (1UL << ESP_SLEEP_WAKEUP_EXT0);
  bool timerWake = wakeup_causes & (1UL << ESP_SLEEP_WAKEUP_TIMER);

  if (buttonWake)
  {
    Serial.println("Woke up by button press");
    showHumidity = !showHumidity;
    Serial.printf("Toggle display mode: %s\n", showHumidity ? "Humidity" : "Temperature");
  }
  else if (timerWake)
  {
    Serial.println("Woke up by timer (15 min interval)");
  }
  else
  {
    Serial.println("Cold boot or unknown wake cause");
  }

  // Read sensor data
  float tempC = 0.0f;
  float humidity = 0.0f;
  const bool readingOk = readSensorData(tempC, humidity);

  if (!readingOk)
  {
    hasDisplayedTemperature = false;
    Serial.println("Skipping display refresh: sensor reading unavailable");
  }
  else
  {
    Serial.printf("Temperature: %.2f°C\n", tempC);
    Serial.printf("Humidity: %.2f%%\n", humidity);

    float displayTempF = constrain(tempC * 9.0f / 5.0f + 32.0f, tempScaleMinF, tempScaleMaxF);
    bool skipRefresh = !showHumidity && timerWake && !buttonWake &&
                       hasDisplayedTemperature &&
                       fabsf(displayTempF - lastDisplayedTempF) < 2.0f;

    if (skipRefresh)
    {
      Serial.println("Skipping display refresh: temperature changed by less than 2 F");
    }
    else
    {
      const int batteryPercent = readBatteryPercent();
      SPI.begin(CLK_PIN, -1, DIN_PIN, CS_PIN);
      display.init(115200, true, 2, false);
      display.setRotation(0); // Portrait, with the display connector at the bottom

      if (showHumidity)
      {
        drawHumidityDisplay(humidity, batteryPercent);
      }
      else
      {
        drawTemperatureDisplay(tempC, batteryPercent);
        lastDisplayedTempF = displayTempF;
        hasDisplayedTemperature = true;
      }

      display.hibernate();
    }
  }

  // Configure deep sleep
  setupSleep();

  // Enter deep sleep
  Serial.println("Entering deep sleep for 15 minutes...");
  delay(100);
  esp_deep_sleep_start();
}

void loop()
{
  // Never reached - ESP32 is in deep sleep after setup()
}

void initSensor()
{
  if (!sht4.begin())
  {
    Serial.println("ERROR: Could not find SHT40 sensor!");
    sensorOk = false;
    return;
  }
  sensorOk = true;
  Serial.println("SHT40 sensor initialized successfully");
}

bool readSensorData(float &temp, float &humidity)
{
  if (!sensorOk)
    return false;
  if (!sht4.read())
  {
    Serial.println("ERROR: Failed to read SHT40 measurement");
    return false;
  }
  temp = sht4.getTemperature();
  humidity = sht4.getHumidity();
  return true;
}

uint8_t lipoVoltsToPercent(float volts)
{
  constexpr uint8_t numPoints = 16;
  constexpr float voltsTable[numPoints] = {3.20f, 3.35f, 3.45f, 3.54f, 3.66f, 3.72f, 3.73f, 3.75f,
                                           3.78f, 3.80f, 3.84f, 3.86f, 3.89f, 3.92f, 3.98f, 4.05f};
  constexpr float percentTable[numPoints] = {0.0f, 1.8f, 3.3f, 5.0f, 10.0f, 20.0f, 25.0f, 30.0f,
                                             40.0f, 50.0f, 60.0f, 70.0f, 75.0f, 80.0f, 90.0f, 100.0f};

  if (volts <= voltsTable[0])
    return 0;
  if (volts >= voltsTable[numPoints - 1])
    return 100;
  for (uint8_t i = 0; i < numPoints - 1; ++i)
  {
    if (volts <= voltsTable[i + 1])
    {
      float fraction = (volts - voltsTable[i]) / (voltsTable[i + 1] - voltsTable[i]);
      return static_cast<uint8_t>(percentTable[i] + fraction * (percentTable[i + 1] - percentTable[i]) + 0.5f);
    }
  }
  return 100;
}

int readBatteryPercent()
{
  analogReadResolution(12);
  analogSetPinAttenuation(BATTERY_PIN, ADC_11db);
  (void)analogReadMilliVolts(BATTERY_PIN);
  uint32_t totalMillivolts = 0;
  for (uint8_t i = 0; i < 8; ++i)
  {
    const int32_t sample = analogReadMilliVolts(BATTERY_PIN);
    if (sample <= 0)
    {
      Serial.println("ERROR: Battery voltage measurement failed or divider is disconnected");
      return -1;
    }
    totalMillivolts += sample;
    delayMicroseconds(200);
  }
  const float batteryVolts = (totalMillivolts / 8.0f) * 2.0f / 1000.0f;
  const int percent = lipoVoltsToPercent(batteryVolts);
  Serial.printf("Battery: %.3f V (%d%%, estimated)\n", batteryVolts, percent);
  return percent;
}

void drawBatteryPercent(int batteryPercent)
{
  char text[12];
  if (batteryPercent < 0)
    snprintf(text, sizeof(text), "BAT --%%");
  else
    snprintf(text, sizeof(text), "BAT %d%%", batteryPercent);
  display.setFont();
  display.setTextSize(1);
  drawCenteredText(text, 30);
}

void drawCenteredText(const char *text, int16_t y)
{
  int16_t x1, y1;
  uint16_t width, height;
  display.getTextBounds(text, 0, y, &x1, &y1, &width, &height);
  display.setCursor((display.width() - width) / 2 - x1, y);
  display.print(text);
}

constexpr int scaleTop = 52;
constexpr int scaleBottom = 285;

int scalePosition(float value, float minimum, float maximum)
{
  const float clampedValue = constrain(value, minimum, maximum);
  return scaleBottom - (int)((clampedValue - minimum) / (maximum - minimum) *
                                 (scaleBottom - scaleTop) +
                             0.5f);
}

void drawScaleBar(float value, float minimum, float maximum)
{
  const int barTop = scalePosition(value, minimum, maximum);
  display.drawRect(57, scaleTop - 1, 15, scaleBottom - scaleTop + 2, GxEPD_BLACK);
  display.fillRect(58, barTop, 13, scaleBottom - barTop, GxEPD_RED);
}

void drawTemperatureDisplay(float tempC, int batteryPercent)
{
  const float tempF = tempC * 9.0f / 5.0f + 32.0f;
  display.setFullWindow();
  display.firstPage();

  do
  {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);
    display.setTextSize(1);
    display.setFont(&FreeMonoBold9pt7b);
    drawCenteredText("TEMPERATURE", 14);
    drawBatteryPercent(batteryPercent);

    display.setFont();
    display.setTextSize(2);
    display.setCursor(15, 26);
    display.print("F");
    display.setCursor(100, 26);
    display.print("C");

    for (int fahrenheit = 0; fahrenheit <= 120; fahrenheit += 2)
    {
      int y = scalePosition(fahrenheit, tempScaleMinF, tempScaleMaxF);
      int tickStart = fahrenheit % 20 == 0 ? 43 : fahrenheit % 10 == 0 ? 48
                                                                       : 52;
      display.drawLine(tickStart, y, 56, y, GxEPD_BLACK);
      if (fahrenheit % 20 == 0)
      {
        int labelX = fahrenheit >= 100 ? 6 : fahrenheit >= 10 ? 18
                                                              : 30;
        display.setCursor(labelX, y - 7);
        display.print(fahrenheit);
      }
    }
    for (int celsius = -16; celsius <= 48; celsius += 2)
    {
      int y = scalePosition(celsius * 9.0f / 5.0f + 32.0f, tempScaleMinF, tempScaleMaxF);
      int tickEnd = celsius % 20 == 0 ? 85 : celsius % 10 == 0 ? 80
                                                               : 76;
      display.drawLine(72, y, tickEnd, y, GxEPD_BLACK);
      if (celsius % 20 == 0)
      {
        display.setCursor(90, y - 7);
        display.print(celsius);
      }
    }
    drawScaleBar(tempF, tempScaleMinF, tempScaleMaxF);
    display.setTextSize(1);
  } while (display.nextPage());
}

void drawHumidityDisplay(float humidity, int batteryPercent)
{
  display.setFullWindow();
  display.firstPage();

  do
  {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);
    display.setTextSize(1);
    display.setFont(&FreeMonoBold9pt7b);
    drawCenteredText("HUMIDITY", 14);
    drawBatteryPercent(batteryPercent);

    display.setFont();
    display.setTextSize(2);
    display.setCursor(15, 26);
    display.print("%");
    display.setCursor(100, 26);
    display.print("%");

    for (int percent = 0; percent <= 100; percent += 2)
    {
      int y = scalePosition(percent, 0.0f, 100.0f);
      int tickStart = percent % 20 == 0 ? 43 : percent % 10 == 0 ? 48
                                                                 : 52;
      int tickEnd = percent % 20 == 0 ? 85 : percent % 10 == 0 ? 80
                                                               : 76;
      display.drawLine(tickStart, y, 56, y, GxEPD_BLACK);
      display.drawLine(72, y, tickEnd, y, GxEPD_BLACK);
      if (percent % 20 == 0)
      {
        int labelX = percent >= 100 ? 6 : percent >= 10 ? 18
                                                        : 30;
        display.setCursor(labelX, y - 7);
        display.print(percent);
        display.setCursor(90, y - 7);
        display.print(percent);
      }
    }
    drawScaleBar(humidity, 0.0f, 100.0f);
    display.setTextSize(1);
  } while (display.nextPage());
}

void setupSleep()
{
  // Configure RTC GPIO for button wake-up
  // Enable RTC pull-up on button pin, disable pull-down
  rtc_gpio_init(BUTTON_PIN);
  rtc_gpio_set_direction(BUTTON_PIN, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pullup_en(BUTTON_PIN);
  rtc_gpio_pulldown_dis(BUTTON_PIN);

  // Enable external interrupt on D9 (active-low)
  esp_sleep_enable_ext0_wakeup(BUTTON_PIN, 0);

  // Enable timer wake-up for 15 minutes (900 seconds)
  esp_sleep_enable_timer_wakeup(15ULL * 60ULL * 1000000ULL);
}
