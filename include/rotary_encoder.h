
#pragma once

#include <Arduino.h>

enum class EncoderEvent {
  ROTATE_CW,
  ROTATE_CCW,
  SINGLE_CLICK,
  DOUBLE_CLICK,
  TRIPLE_CLICK,
  LONG_PRESS,
  VERY_LONG_PRESS
};

using EncoderEventCallback = void (*)(EncoderEvent event);

void rotaryEncoderInit();
void rotaryEncoderUpdate(EncoderEventCallback callback);
