#include "button_handler.h"

static uint8_t s_pin = 9;
static bool s_lastRaw = HIGH;
static bool s_stable = HIGH;
static unsigned long s_debounceMs = 0;
static unsigned long s_pressStartMs = 0;
static unsigned long s_lastReleaseMs = 0;
static uint8_t s_clickCount = 0;
static bool s_longFired = false;

static const unsigned long DEBOUNCE_MS = 20;
static const unsigned long MULTI_CLICK_GAP_MS = 400;
static const unsigned long LONG_PRESS_MS = 1200;

void buttonInit(uint8_t pin) {
  s_pin = pin;
  pinMode(s_pin, INPUT_PULLUP);
}

ButtonEvent buttonPoll() {
  unsigned long now = millis();
  bool raw = digitalRead(s_pin);

  if (raw != s_lastRaw) {
    s_debounceMs = now;
    s_lastRaw = raw;
  }

  if (now - s_debounceMs >= DEBOUNCE_MS && raw != s_stable) {
    s_stable = raw;
    if (s_stable == LOW) {
      // 按下
      s_pressStartMs = now;
      s_longFired = false;
    } else {
      // 松开
      if (!s_longFired) {
        s_clickCount++;
        s_lastReleaseMs = now;
      }
    }
  }

  // 长按判定
  if (s_stable == LOW && !s_longFired && (now - s_pressStartMs >= LONG_PRESS_MS)) {
    s_longFired = true;
    s_clickCount = 0;
    return BTN_LONG_PRESS;
  }

  // 多击超时结算
  if (s_stable == HIGH && s_clickCount > 0 && (now - s_lastReleaseMs >= MULTI_CLICK_GAP_MS)) {
    uint8_t count = s_clickCount;
    s_clickCount = 0;
    if (count == 1) return BTN_SINGLE_CLICK;
    if (count == 2) return BTN_DOUBLE_CLICK;
    return BTN_TRIPLE_CLICK;
  }

  return BTN_NONE;
}
