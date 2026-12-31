#pragma once
#include <Arduino.h>

// 按键事件类型
enum ButtonEvent {
  BTN_NONE = 0,       // 无事件
  BTN_SINGLE_CLICK,   // 单击
  BTN_DOUBLE_CLICK,   // 双击
  BTN_TRIPLE_CLICK,   // 三击
  BTN_LONG_PRESS      // 长按
};

// 初始化按键引脚（上拉输入）
void buttonInit(uint8_t pin);
// 轮询按键状态并返回触发的事件
ButtonEvent buttonPoll();
