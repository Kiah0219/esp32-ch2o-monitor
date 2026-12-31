#pragma once
#include <Arduino.h>

// 初始化电源检测引脚与 ADC 分辨率
void powerInit();
// 读取电池电压 (V)
float powerReadBatVoltage();
// 根据电池电压估算电量百分比 (0~100%)
int powerCalcBatPercent(float voltage);
// 检测是否接入 USB 供电
bool powerIsUsbConnected();
