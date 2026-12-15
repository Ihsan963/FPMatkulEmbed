#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "driver/rtc_io.h"
#include "esp_sleep.h"

#define PIN_BUTTON GPIO_NUM_4
#define PIN_DS18B20 5
#define PIN_SDA 8
#define PIN_SCL 9

#define OLED_W 128
#define OLED_H 64
#define OLED_ADDR 0x3C
Adafruit_SSD1306 display(OLED_W, OLED_H, &Wire, -1);

OneWire oneWire(PIN_DS18B20);
DallasTemperature sensors(&oneWire);

const uint32_t CONVERSION_MS = 800;
const uint32_t SHOW_MS = 5000;

RTC_DATA_ATTR uint32_t bootCount = 0;

void lightSleepMs(uint32_t ms) {
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_light_sleep_start();
}

void waitButtonRelease() {
  while (digitalRead(PIN_BUTTON) == LOW) {
    delay(10);
  }
  delay(50);
}

void goDeepSleep() {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext0_wakeup(PIN_BUTTON, 0);
  rtc_gpio_pullup_en(PIN_BUTTON);
  rtc_gpio_pulldown_dis(PIN_BUTTON);
  Serial.println("Masuk deep-sleep...");
  Serial.flush();
  esp_deep_sleep_start();
}

void setup() {
  Serial.begin(115200);
  delay(100);
  bootCount++;

  rtc_gpio_deinit(PIN_BUTTON);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  Serial.printf("\nBoot ke-%lu, penyebab wake-up: %d (2 = EXT0 tombol)\n",
                (unsigned long)bootCount, (int)cause);

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED tidak ditemukan! Cek kabel SDA/SCL dan alamat 0x3C.");
    waitButtonRelease();
    goDeepSleep();
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Mengukur suhu...");
  display.display();

  sensors.begin();
  sensors.setResolution(12);
  sensors.setWaitForConversion(false);
  sensors.requestTemperatures();
  lightSleepMs(CONVERSION_MS);
  float tempC = sensors.getTempCByIndex(0);

  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println("Suhu sekarang:");
  display.setTextSize(3);
  display.setCursor(0, 24);
  if (tempC == DEVICE_DISCONNECTED_C) {
    display.setTextSize(2);
    display.println("Sensor?");
  } else {
    display.printf("%.1f", tempC);
    display.setTextSize(2);
    display.print(" C");
  }
  display.display();
  delay(SHOW_MS);

  if (tempC == DEVICE_DISCONNECTED_C) {
    Serial.printf("Boot ke-%lu, sensor DS18B20 tidak terbaca. Cek resistor 4,7k dan kabel data.\n",
                  (unsigned long)bootCount);
  } else {
    Serial.printf("Boot ke-%lu, suhu: %.2f C\n", (unsigned long)bootCount, tempC);
  }

  display.ssd1306_command(SSD1306_DISPLAYOFF);

  waitButtonRelease();
  goDeepSleep();
}

void loop() {
}
