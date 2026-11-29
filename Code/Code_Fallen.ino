#include <Arduino.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include "sprites.h" // 43 frames (64x64) + LibreSprite durations

// ============================================================================
// 1. "DESK BUDDY" PCB PINOUT (Do not map SW1/SW2)
// ============================================================================

constexpr uint8_t PIN_BTN_LEFT  = 4; // J4 pin 2
constexpr uint8_t PIN_BTN_OK    = 6; // J4 pin 3
constexpr uint8_t PIN_BTN_RIGHT = 7; // J4 pin 4

constexpr uint8_t PIN_DHT = 8; // J5 pin 2 (10k pull-up R5 already on PCB)
#define DHT_TYPE DHT22

constexpr uint8_t PIN_TFT_MOSI = 11; // J2 TFT_SDA
constexpr uint8_t PIN_TFT_SCLK = 12; // J2 TFT_SCL
constexpr uint8_t PIN_TFT_CS   = 10; // J2 TFT_CS
constexpr uint8_t PIN_TFT_DC   = 9;  // J2 TFT_DC
constexpr uint8_t PIN_TFT_RST  = 14; // J2 TFT_RST
constexpr uint8_t PIN_TFT_BLK  = 13; // J2 TFT_BLK

SPIClass spiTFT(FSPI);
Adafruit_ST7789 tft(&spiTFT, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
DHT dht(PIN_DHT, DHT_TYPE);

float temperature = NAN;
float humidity    = NAN;
float tempMin = 999.0f, tempMax = -999.0f;
float humMin  = 999.0f, humMax  = -999.0f;

uint32_t petUntilMs = 0; // "Petting" animation triggered by OK on Page 0

enum Mood : uint8_t {
  MOOD_NO_SENSOR,
  MOOD_HOT,
  MOOD_DRY,
  MOOD_HAPPY,
  MOOD_SUPER_HAPPY
};

Mood getCurrentMood(uint32_t now) {
  if (now < petUntilMs) return MOOD_SUPER_HAPPY;
  if (isnan(temperature) || isnan(humidity)) return MOOD_NO_SENSOR;
  if (temperature >= 28.0f) return MOOD_HOT;
  if (humidity < 35.0f)     return MOOD_DRY;
  if (temperature >= 20.0f && temperature <= 24.0f && humidity >= 45.0f && humidity <= 60.0f) {
    return MOOD_SUPER_HAPPY;
  }
  return MOOD_HAPPY;
}

// Computes a 0-100% comfort score (ideal: 22 C and 52% humidity)
uint8_t getComfortScore() {
  if (isnan(temperature) || isnan(humidity)) return 0;

  float tempPenalty = fabsf(temperature - 22.0f) * 7.0f; // -7 pts per degree off
  float humPenalty  = fabsf(humidity - 52.0f) * 1.5f;    // -1.5 pts per % off
  float score = 100.0f - tempPenalty - humPenalty;

  if (score < 5.0f)   return 5;
  if (score > 100.0f) return 100;
  return static_cast<uint8_t>(score);
}

// Draws the comfort bar on the right half of the screen (x=185, y=112)
void drawComfortBar(int x, int y, int w, int h) {
  tft.drawRect(x, y, w, h, 0x8410); // Gray border

  if (isnan(temperature) || isnan(humidity)) {
    tft.fillRect(x + 2, y + 2, w - 4, h - 4, ST77XX_BLACK);
    return;
  }

  uint8_t score = getComfortScore();
  int innerW = w - 4;
  int fillW  = (innerW * score) / 100;

  uint16_t barColor = ST77XX_RED;
  if (score >= 75)      barColor = ST77XX_GREEN;
  else if (score >= 45) barColor = ST77XX_ORANGE;

  if (fillW > 0) {
    tft.fillRect(x + 2, y + 2, fillW, h - 4, barColor);
  }
  if (fillW < innerW) {
    tft.fillRect(x + 2 + fillW, y + 2, innerW - fillW, h - 4, ST77XX_BLACK);
  }
}

void drawPetRock(uint8_t frameIdx, int x0, int y0) {
  if (frameIdx >= FRAME_COUNT) frameIdx = 0; // Bounds safety check
  tft.startWrite();
  for (int y = 0; y < SPRITE_H; y++) {
    for (int x = 0; x < SPRITE_W; x++) {
      uint16_t color = pgm_read_word(&SPRITE_FRAMES[frameIdx][y * SPRITE_W + x]);
      if (color == 0x0001) color = ST77XX_BLACK;
      tft.writeFillRect(x0 + x * 2, y0 + y * 2, 2, 2, color);
    }
  }
  tft.endWrite();
}

// ============================================================================
// 2. BUTTON HANDLER (30 ms debounce)
// ============================================================================

struct Button {
  const uint8_t pin;
  bool lastRaw;
  bool stable;
  uint32_t lastChangeMs;
  bool justPressed;

  void update() {
    justPressed = false;
    bool raw = digitalRead(pin);

    if (raw != lastRaw) {
      lastChangeMs = millis();
      lastRaw = raw;
    }

    if ((millis() - lastChangeMs) >= 30) {
      if (raw != stable) {
        stable = raw;
        if (stable == LOW) justPressed = true;
      }
    }
  }
};

Button btnLeft  = {PIN_BTN_LEFT,  HIGH, HIGH, 0, false};
Button btnOk    = {PIN_BTN_OK,    HIGH, HIGH, 0, false};
Button btnRight = {PIN_BTN_RIGHT, HIGH, HIGH, 0, false};

int currentPage = 0; // 0 = Buddy, 1 = Climate, 2 = System
int lastDrawnPage = -1;
const uint8_t BRIGHTNESS_LEVELS[3] = {80, 190, 255};
uint8_t brightnessIdx = 1; // 75% default

// ============================================================================
// 3. SETUP
// ============================================================================

void setup() {
  Serial.begin(115200);
  uint32_t start = millis();
  while (!Serial && (millis() - start < 1500)) {
    delay(10);
  }

  pinMode(PIN_BTN_LEFT,  INPUT_PULLUP);
  pinMode(PIN_BTN_OK,    INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);

  dht.begin();

  ledcAttach(PIN_TFT_BLK, 5000, 8);
  ledcWrite(PIN_TFT_BLK, BRIGHTNESS_LEVELS[brightnessIdx]);

  spiTFT.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
  spiTFT.setFrequency(40000000);
  tft.init(240, 320);
  tft.setRotation(1); // Landscape 320x240
  tft.fillScreen(ST77XX_BLACK);

  Serial.println("=== Desk Buddy: Firmware Ready! ===");
}

// ============================================================================
// 4. MAIN LOOP
// ============================================================================

void loop() {
  uint32_t now = millis();

  // --- Serial diagnostics every 5s ---
  static uint32_t lastPing = 0;
  if (now - lastPing >= 5000) {
    lastPing = now;
    Serial.printf("Uptime: %lu sec | Free PSRAM: %d KB\n", now / 1000, ESP.getFreePsram() / 1024);
  }

  // --- Buttons ---
  btnLeft.update();
  btnOk.update();
  btnRight.update();

  if (btnLeft.justPressed) {
    currentPage = (currentPage + 2) % 3;
    Serial.printf("[LEFT]  Page: %d\n", currentPage);
  }

  if (btnRight.justPressed) {
    currentPage = (currentPage + 1) % 3;
    Serial.printf("[RIGHT] Page: %d\n", currentPage);
  }

  if (btnOk.justPressed) {
    if (currentPage == 0) {
      petUntilMs = now + 5000;
      Serial.println("[OK] Petting buddy!");
    } else if (currentPage == 2) {
      brightnessIdx = (brightnessIdx + 1) % 3;
      ledcWrite(PIN_TFT_BLK, BRIGHTNESS_LEVELS[brightnessIdx]);
      Serial.printf("[OK] Brightness: %d/255\n", BRIGHTNESS_LEVELS[brightnessIdx]);
    }
  }

  // --- DHT22 reading every 2.5s ---
  static uint32_t lastDhtMs = 0;
  if (now - lastDhtMs >= 2500) {
    lastDhtMs = now;
    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (!isnan(t) && !isnan(h)) {
      temperature = t;
      humidity = h;
      if (t < tempMin) tempMin = t;
      if (t > tempMax) tempMax = t;
      if (h < humMin)  humMin  = h;
      if (h > humMax)  humMax  = h;
      Serial.printf("[DHT] Temp: %.1f C | Hum: %.0f %% | Comfort: %d%%\n", temperature, humidity, getComfortScore());
    } else {
      Serial.println("[DHT] Reading error (normal if sensor not connected)");
    }
  }

  // --- Page switch: draw static layout once ---
  if (currentPage != lastDrawnPage) {
    lastDrawnPage = currentPage;
    tft.fillScreen(ST77XX_BLACK);

    if (currentPage == 0) {
      tft.setTextSize(1);
      tft.setTextColor(0x8410, ST77XX_BLACK);
      tft.setCursor(185, 98);
      tft.print("ROOM COMFORT");
    }

    // Bottom navigation tabs
    tft.setTextSize(1);
    tft.setCursor(15, 225);
    tft.setTextColor(currentPage == 0 ? ST77XX_GREEN : 0x8410);
    tft.print("[0: BUDDY]");
    tft.setCursor(120, 225);
    tft.setTextColor(currentPage == 1 ? ST77XX_GREEN : 0x8410);
    tft.print("[1: CLIMATE]");
    tft.setCursor(225, 225);
    tft.setTextColor(currentPage == 2 ? ST77XX_GREEN : 0x8410);
    tft.print("[2: SYSTEM]");
  }

  // --- PAGE 0: BUDDY + WEATHER + COMFORT BAR ---
  if (currentPage == 0) {
    Mood mood = getCurrentMood(now);

    static uint32_t lastWeatherMs = 0;
    if (now - lastWeatherMs >= 500) {
      lastWeatherMs = now;

      tft.setTextSize(2);
      if (!isnan(temperature) && !isnan(humidity)) {
        tft.setTextColor(ST77XX_ORANGE, ST77XX_BLACK);
        tft.setCursor(185, 20);
        tft.printf("%.1f C  ", temperature);

        tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
        tft.setCursor(185, 48);
        tft.printf("%.0f %%   ", humidity);
      } else {
        tft.setTextColor(0x8410, ST77XX_BLACK);
        tft.setCursor(185, 20);
        tft.print("--.- C ");
        tft.setCursor(185, 48);
        tft.print("-- %   ");
      }

      // Comfort bar (x=185, y=112, width=115, height=16)
      drawComfortBar(185, 112, 115, 16);

      // Mood status label below bar
      tft.setTextSize(1);
      tft.setCursor(185, 138);
      switch (mood) {
        case MOOD_NO_SENSOR:
          tft.setTextColor(0x8410, ST77XX_BLACK);
          tft.print("Waiting sensor...  ");
          break;
        case MOOD_HOT:
          tft.setTextColor(ST77XX_RED, ST77XX_BLACK);
          tft.print("Too hot in here!   ");
          break;
        case MOOD_DRY:
          tft.setTextColor(ST77XX_ORANGE, ST77XX_BLACK);
          tft.print("Air is too dry!    ");
          break;
        case MOOD_SUPER_HAPPY:
          tft.setTextColor(ST77XX_GREEN, ST77XX_BLACK);
          tft.print(now < petUntilMs ? "Happy rock! <3     " : "Perfect comfort!   ");
          break;
        default:
          tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
          tft.print("Feeling good :)    ");
          break;
      }
    }

    // Pet Rock pixel-art animation (128x128 px on the left)
    static uint32_t lastAnimMs = 0;
    static uint8_t animFrame = 0;
    if (now - lastAnimMs >= FRAME_DURATIONS[animFrame]) {
      lastAnimMs = now;
      uint8_t startFrame = 7, endFrame = 20;

      switch (mood) {
        case MOOD_NO_SENSOR:   startFrame = 0;  endFrame = 6;  break;
        case MOOD_HAPPY:       startFrame = 7;  endFrame = 20; break;
        case MOOD_HOT:
        case MOOD_DRY:         startFrame = 21; endFrame = 29; break;
        case MOOD_SUPER_HAPPY: startFrame = 30; endFrame = 42; break;
      }

      animFrame++;
      if (animFrame < startFrame || animFrame > endFrame) {
        animFrame = startFrame;
      }
      drawPetRock(animFrame, 30, 55);
    }
  }

  // --- PAGE 1: CLIMATE (MIN / MAX) ---
  else if (currentPage == 1) {
    static uint32_t lastClimMs = 0;
    if (now - lastClimMs >= 500) {
      lastClimMs = now;
      tft.setTextSize(2);
      tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
      tft.setCursor(20, 20);
      tft.print("CLIMATE HISTORY");

      tft.setCursor(20, 65);
      tft.setTextColor(ST77XX_ORANGE, ST77XX_BLACK);
      if (tempMax > -900.0f) tft.printf("Temp: %.1fC (%.1f..%.1f) ", temperature, tempMin, tempMax);
      else tft.print("Temp: Waiting...         ");

      tft.setCursor(20, 105);
      tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
      if (humMax > -900.0f) tft.printf("Hum : %.0f%%  (%.0f..%.0f%%) ", humidity, humMin, humMax);
      else tft.print("Hum : Waiting...         ");

      tft.setCursor(20, 145);
      tft.setTextColor(ST77XX_GREEN, ST77XX_BLACK);
      if (!isnan(temperature)) tft.printf("Comfort index: %d%%     ", getComfortScore());
      else tft.print("Comfort index: --%       ");
    }
  }

  // --- PAGE 2: SYSTEM ---
  else if (currentPage == 2) {
    static uint32_t lastSysMs = 0;
    if (now - lastSysMs >= 500) {
      lastSysMs = now;
      tft.setTextSize(2);
      tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
      tft.setCursor(20, 20);
      tft.print("SYSTEM INFO");

      tft.setCursor(20, 65);
      tft.printf("Uptime : %lu s   ", now / 1000);

      tft.setCursor(20, 100);
      tft.printf("PSRAM  : %d KB  ", ESP.getFreePsram() / 1024);

      tft.setCursor(20, 135);
      tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
      tft.printf("Screen [OK]: %d%%  ", (BRIGHTNESS_LEVELS[brightnessIdx] * 100) / 255);
    }
  }
}