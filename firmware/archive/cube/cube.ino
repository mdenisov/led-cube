#define LED_PIN PIN_PB1

#define WIDTH 3     // ширина матрицы
#define HEIGHT 3    // высота матрицы
#define SEGMENTS 6  // диодов в одном "пикселе" (для создания матрицы из кусков ленты)
#define NUM_LEDS WIDTH *HEIGHT * 6
#define BRIGHTNESS 30
#define MATRIX_TYPE 0  // тип матрицы: 0 - зигзаг, 1 - параллельная
#define MAX_VOLTS 3.3
#define MAX_MILLIAMPS 850
#define LED_TYPE WS2812B
#define COLOR_ORDER GRB
#define UPDATES_PER_SECOND 100

#define EFFECT_SCALE 100
#define EFFECT_SPEED 20
#define MAX_DIMENSION (max(WIDTH, HEIGHT))

#include <SparkFun_ADXL345.h>
#include <FastLED.h>
#include <EEPROM.h>

ADXL345 adxl = ADXL345();
CRGB leds[NUM_LEDS];

boolean activity = true;
boolean saveMode = false;
uint32_t saveModeTimer = millis();
uint32_t restTimer = millis();
uint32_t effectTimer = millis();
uint16_t effectSpeed = EFFECT_SPEED;
int8_t currentEffect = 0;

/* Maxtrix Cube
 *
 *
 *  02 01 00
 *  05 04 03
 *  08 07 06
 * ----------
 *  11 10 09 | 20 19 18 | 29 28 27 | 38 37 36
 *  14 13 12 | 23 22 21 | 32 31 30 | 41 40 39
 *  17 16 15 | 26 25 24 | 35 34 33 | 44 43 42
 *                                  ----------
 *                                   53 52 51
 *                                   50 49 48
 *                                   47 46 45
 */

void setup() {
  Serial.begin(9600);
  Serial.println("Started");

  if (EEPROM.read(198) != 20) {
    EEPROM.put(198, 20);
    EEPROM.put(200, 0);
  }

  pinMode(LED_PIN, OUTPUT);

  adxl.powerOn();
  adxl.setRangeSetting(2);

  adxl.setActivityXYZ(1, 0, 0);
  adxl.setActivityThreshold(300);

  adxl.setInactivityXYZ(1, 0, 0);
  adxl.setInactivityThreshold(75);
  adxl.setTimeInactivity(5);

  adxl.setTapDetectionOnXYZ(1, 1, 1);
  adxl.setTapThreshold(50);
  adxl.setTapDuration(15);

  adxl.setDoubleTapLatency(80);
  adxl.setDoubleTapWindow(200);

  adxl.setFreeFallThreshold(7);
  adxl.setFreeFallDuration(30);

  adxl.InactivityINT(0);
  adxl.ActivityINT(0);
  adxl.FreeFallINT(1);
  adxl.doubleTapINT(1);
  adxl.singleTapINT(0);

  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);  //.setCorrection(TypicalLEDStrip);
  FastLED.setBrightness(BRIGHTNESS);
  FastLED.setMaxPowerInVoltsAndMilliamps(MAX_VOLTS, MAX_MILLIAMPS);
}

void loop() {
  int x, y, z;
  adxl.readAccel(&x, &y, &z);

  // currentPosition = whichSideUp(x, y, z);
  waitForRest(x, y, z);

  if (activity) {
    restTimer = millis();

    disableSaveMode();

    if (millis() - effectTimer >= effectSpeed) {
      effectTimer = millis();

      switch (currentEffect) {
        case 0:
          rainbowEffect();
          break;
      }

      FastLED.show();
    }
  } else {
    if (millis() - restTimer >= 10 * 1000) {
      enableSaveMode();
    }
  }

  ADXL_ISR();
}

int prevEffect;
void ADXL_ISR() {
  byte interrupts = adxl.getInterruptSource();

  if (adxl.triggered(interrupts, ADXL345_FREE_FALL)) {
    Serial.println("*** FREE FALL ***");

    // prevEffect = ledFx.effect;
    // ledFx.setEffect(8);
  } else {
    // if (prevEffect >= 0)
    // {
    //   ledFx.setEffect(prevEffect);
    // }

    // prevEffect = -1;
  }

  if (adxl.triggered(interrupts, ADXL345_INACTIVITY)) {
    Serial.println("*** INACTIVITY ***");

    // activity = false;
  }

  if (adxl.triggered(interrupts, ADXL345_ACTIVITY)) {
    Serial.println("*** ACTIVITY ***");

    // activity = true;
  }

  if (adxl.triggered(interrupts, ADXL345_DOUBLE_TAP)) {
    Serial.println("*** DOUBLE TAP ***");

    setNextEffect();
  }

  if (adxl.triggered(interrupts, ADXL345_SINGLE_TAP)) {
    Serial.println("*** TAP ***");
  }
}

// rest and power
int lastAccels[3];
void waitForRest(int &x, int &y, int &z) {
  float restThreshold = 40;
  int accelDeltas[3] = { 0, 0, 0 };
  int accels[3] = { x, y, z };

  for (size_t i = 0; i < 3; i++) {
    accelDeltas[i] = fabs(accels[i] - lastAccels[i]);
  }

  // lastAccels = {x, y, z};
  lastAccels[0] = x;
  lastAccels[1] = y;
  lastAccels[2] = z;

  // Serial.printf("accels: %d, %d, %d", accels[0], accels[1], accels[2]);
  // Serial.println();
  // Serial.printf("accelDeltas: %d, %d, %d", accelDeltas[0], accelDeltas[1], accelDeltas[2]);
  // Serial.println();

  if (
    accelDeltas[0] < restThreshold && accelDeltas[1] < restThreshold && accelDeltas[2] < restThreshold) {
    activity = false;
  } else {
    activity = true;
  }
}

void disableLed() {
  fillAll(CRGB::Black);
  FastLED.show();
}

void enableSaveMode() {
  if (saveMode || millis() - saveModeTimer < 1000) {
    return;
  }

  saveMode = true;
  saveModeTimer = millis();
  adxl.setLowPower(true);
  disableLed();
}

void disableSaveMode() {
  if (!saveMode || millis() - saveModeTimer < 1000) {
    return;
  }

  saveMode = false;
  saveModeTimer = millis();
  adxl.setLowPower(false);
  // ledFx.enable();
}

void saveCurrentEffect(uint8_t effect) {
  EEPROM.put(200, effect);
}

void setNextEffect() {
  ledFx.setNextEffect();

  saveCurrentEffect(ledFx.effect);

  Serial.print("effect: ");
  Serial.println(ledFx.effect);
}
