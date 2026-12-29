#pragma once
#include <Arduino.h>

enum ButtonEvent {
  BTN_NONE = 0,
  BTN_SINGLE_CLICK,
  BTN_DOUBLE_CLICK,
  BTN_TRIPLE_CLICK,
  BTN_LONG_PRESS
};

void buttonInit(uint8_t pin);
ButtonEvent buttonPoll();
