
#include "rotary_encoder.h"
#include <Arduino.h>

// Hardware pins
static constexpr uint8_t ENCODER_CLK = 7;
static constexpr uint8_t ENCODER_DT = 8;
static constexpr uint8_t ENCODER_SW = 9;

// Configurable timing (milliseconds)
static constexpr unsigned long DEBOUNCE_MS = 20;
static constexpr unsigned long DOUBLE_CLICK_MS = 250;
static constexpr unsigned long LONG_PRESS_MS = 500;
static constexpr unsigned long VERY_LONG_PRESS_MS = 1500;

// Rotation state
static volatile int encoderSteps = 0;
static volatile uint8_t lastEncoderState = 0;

static void IRAM_ATTR encoderISR() {
  uint8_t state = (digitalRead(ENCODER_CLK) << 1) | digitalRead(ENCODER_DT);

  static const int8_t transitionTable[16] = {0,  -1, 1, 0, 1, 0, 0,  -1,
                                             -1, 0,  0, 1, 0, 1, -1, 0};

  uint8_t index = (lastEncoderState << 2) | state;
  encoderSteps += transitionTable[index];
  lastEncoderState = state;
}

// Button debounce state
static int lastButtonReading = HIGH;
static int stableButtonState = HIGH;
static unsigned long lastButtonChangeTime = 0;

// Press duration
static unsigned long pressStartTime = 0;

// Delay click delivery until the single/double/triple sequence is complete.
static uint8_t clickCount = 0;
static unsigned long firstClickTime = 0;
static bool longPressTriggered = false;

void rotaryEncoderInit() {
  pinMode(ENCODER_CLK, INPUT_PULLUP);
  pinMode(ENCODER_DT, INPUT_PULLUP);
  pinMode(ENCODER_SW, INPUT_PULLUP);

  lastEncoderState = (digitalRead(ENCODER_CLK) << 1) | digitalRead(ENCODER_DT);

  attachInterrupt(digitalPinToInterrupt(ENCODER_CLK), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENCODER_DT), encoderISR, CHANGE);
}

void rotaryEncoderUpdate(EncoderEventCallback callback) {
  if (callback == nullptr) {
    return;
  }

  const unsigned long now = millis();

  // Rotation detection
  static int accumulatedSteps = 0;

  int steps;

  noInterrupts();
  steps = encoderSteps;
  encoderSteps = 0;
  interrupts();

  accumulatedSteps += steps;

  while (accumulatedSteps >= 2) {
    callback(EncoderEvent::ROTATE_CW);
    accumulatedSteps -= 2;
  }

  while (accumulatedSteps <= -2) {
    callback(EncoderEvent::ROTATE_CCW);
    accumulatedSteps += 2;
  }

  // Button debounce
  const int reading = digitalRead(ENCODER_SW);

  if (reading != lastButtonReading) {
    lastButtonChangeTime = now;
    lastButtonReading = reading;
  }

  if ((now - lastButtonChangeTime) >= DEBOUNCE_MS &&
      reading != stableButtonState) {

    stableButtonState = reading;

    if (stableButtonState == LOW) {
      pressStartTime = now;
      longPressTriggered = false;
    } else {
      if (!longPressTriggered && now - pressStartTime < LONG_PRESS_MS) {
        if (clickCount == 0 || now - firstClickTime > DOUBLE_CLICK_MS) {
          if (clickCount == 1) callback(EncoderEvent::SINGLE_CLICK);
          if (clickCount == 2) callback(EncoderEvent::DOUBLE_CLICK);
          clickCount = 0;
          firstClickTime = now;
        }

        clickCount++;
        if (clickCount == 3) {
          clickCount = 0;
          callback(EncoderEvent::TRIPLE_CLICK);
        }
      }
    }
  }

  // Detect long press while button remains held.
  if (stableButtonState == LOW && pressStartTime != 0) {
    unsigned long duration = now - pressStartTime;

    if (duration >= LONG_PRESS_MS && !longPressTriggered) {
      callback(EncoderEvent::LONG_PRESS);
      longPressTriggered = true;
      clickCount = 0;
    }
  }

  if (clickCount > 0 && now - firstClickTime > DOUBLE_CLICK_MS) {
    if (clickCount == 1) callback(EncoderEvent::SINGLE_CLICK);
    if (clickCount == 2) callback(EncoderEvent::DOUBLE_CLICK);
    clickCount = 0;
  }
}
