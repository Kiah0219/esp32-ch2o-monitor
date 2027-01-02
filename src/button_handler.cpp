// ============================================================
// button_handler.cpp - 单按键手势识别（消抖 + 单击/双击/三击/长按）
// 通过轮询方式实现，不依赖中断，主循环每圈调用 buttonPoll()
// ============================================================
#include "button_handler.h"

// ---- 按键状态机内部状态 ----
static uint8_t s_pin = 9;              // 按键引脚，默认 BOOT 键
static bool s_lastRaw = HIGH;          // 上一次原始电平，用于检测电平变化
static bool s_stable = HIGH;           // 消抖后的稳定电平
static unsigned long s_debounceMs = 0; // 最近一次电平跳变时间戳
static unsigned long s_pressStartMs = 0; // 本次按下开始时间戳
static unsigned long s_lastReleaseMs = 0; // 最近一次松开时间戳
static uint8_t s_clickCount = 0;       // 当前连续点击次数
static bool s_longFired = false;       // 本次按下是否已触发长按

// ---- 时间参数 ----
static const unsigned long DEBOUNCE_MS = 20;        // 消抖时间 20ms
static const unsigned long MULTI_CLICK_GAP_MS = 400; // 多击判定间隔 400ms
static const unsigned long LONG_PRESS_MS = 1200;     // 长按判定 1200ms

void buttonInit(uint8_t pin) {
  s_pin = pin;
  pinMode(s_pin, INPUT_PULLUP); // 使用内部上拉，按下为低电平
}

ButtonEvent buttonPoll() {
  unsigned long now = millis();
  bool raw = digitalRead(s_pin);

  // 电平发生变化时重置消抖计时
  if (raw != s_lastRaw) {
    s_debounceMs = now;
    s_lastRaw = raw;
  }

  // 电平稳定超过消抖时间后更新稳定状态
  if (now - s_debounceMs >= DEBOUNCE_MS && raw != s_stable) {
    s_stable = raw;
    if (s_stable == LOW) {
      // 按下
      s_pressStartMs = now;
      s_longFired = false;
    } else {
      // 松开：未触发长按时累计一次点击
      if (!s_longFired) {
        s_clickCount++;
        s_lastReleaseMs = now;
      }
    }
  }

  // 长按判定：按住达到 LONG_PRESS_MS 立即触发一次并清空点击计数
  if (s_stable == LOW && !s_longFired && (now - s_pressStartMs >= LONG_PRESS_MS)) {
    s_longFired = true;
    s_clickCount = 0;
    return BTN_LONG_PRESS;
  }

  // 多击超时结算：松开后静默超过 MULTI_CLICK_GAP_MS 才确定手势
  if (s_stable == HIGH && s_clickCount > 0 && (now - s_lastReleaseMs >= MULTI_CLICK_GAP_MS)) {
    uint8_t count = s_clickCount;
    s_clickCount = 0;
    if (count == 1) return BTN_SINGLE_CLICK;
    if (count == 2) return BTN_DOUBLE_CLICK;
    return BTN_TRIPLE_CLICK;
  }

  return BTN_NONE;
}
