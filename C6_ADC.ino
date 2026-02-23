#include <Arduino.h>
#include <Wire.h>

#define BTN_PIN   9
#define ADC_PIN   4

#define SDA_PIN   6
#define SCL_PIN   7

#define LED_ADDR  0x70

#define GAP_TIME  100

constexpr uint32_t DEBOUNCE_TIME = 50; // 50 ms.

static volatile bool clicked = false;

static void ARDUINO_ISR_ATTR btnISR() {
  static uint32_t lastTime = 0;

  if ((digitalRead(BTN_PIN) == HIGH) && (millis() - lastTime > DEBOUNCE_TIME))
    clicked = true;
  lastTime = millis();
}

static bool ledInit() {
  Wire.beginTransmission(LED_ADDR);
  Wire.write(0x21);
  if (Wire.endTransmission() != 0)
    return false;
  Wire.beginTransmission(LED_ADDR);
  Wire.write(0x81);
  return Wire.endTransmission() == 0;
}

static bool ledBright(uint8_t bright) {
  Wire.beginTransmission(LED_ADDR);
  Wire.write(0xE0 | (bright < 15 ? bright : 15));
  return Wire.endTransmission() == 0;
}

static bool ledWrite(const uint16_t *data) {
  Wire.beginTransmission(LED_ADDR);
  Wire.write(0);
  Wire.write((uint8_t*)data, 8);
  return Wire.endTransmission() == 0;
}

static void adcRead(uint32_t *avg, uint32_t *median) {
  constexpr uint8_t MEDIAN = 9; // Must be odd for median!

  uint32_t raws[MEDIAN];
  uint32_t sum = 0;

  for (uint8_t i = 0; i < MEDIAN; ++i) {
    raws[i] = analogReadMilliVolts(ADC_PIN);
    sum += raws[i];
  }
  for (uint8_t i = 0; i < MEDIAN - 1; ++i) {
    for (uint8_t j = i + 1; j < MEDIAN; ++j) {
      if (raws[j] < raws[i]) {
        auto t = raws[i];
        raws[i] = raws[j];
        raws[j] = t;
      }
    }
  }
  if (avg)
    *avg = sum / MEDIAN;
  if (median)
    *median = raws[MEDIAN / 2];
}

void setup() {
  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN);
  if ((! ledInit()) || (! ledBright(15))) {
    Serial.println("LED not detected!");
    Serial.flush();
    esp_deep_sleep_start();
  }

  pinMode(BTN_PIN, INPUT_PULLUP);
  attachInterrupt(BTN_PIN, btnISR, CHANGE);

  Serial.println("Median\tAverage");
}

void loop() {
  constexpr uint16_t DOT = 0x4000; // '.'
  constexpr uint16_t V = 0x0C30; // 'V'

  const uint16_t DIGITS[10] = {
    0x003F,
    0x0406,
    0x00DB,
    0x00CF,
    0x00E6,
    0x00ED,
    0x00FD,
    0x1401,
    0x00FF,
    0x00EF
  };

  static bool average = false;

  uint16_t leds[4];
  uint32_t avg, median;
   
  adcRead(&avg, &median);

  if (clicked) {
    average = ! average;
    clicked = false;
  }
  if (average) {
    leds[0] = DIGITS[avg / 1000] | DOT;
    leds[1] = DIGITS[(avg % 1000) / 100];
    leds[2] = DIGITS[(avg % 100) / 10];
    leds[3] = V | DOT;
  } else {
    leds[0] = DIGITS[median / 1000] | DOT;
    leds[1] = DIGITS[(median % 1000) / 100];
    leds[2] = DIGITS[(median % 100) / 10];
    leds[3] = V;
  }
  ledWrite(leds);
  Serial.printf("%lu.%02lu V\t%lu.%02lu V\n", median / 1000, (median % 1000) / 10, avg / 1000, (avg % 1000) / 10);
  delay(GAP_TIME);
}
