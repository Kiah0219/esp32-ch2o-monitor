#pragma once
#include <Arduino.h>

// 初始化甲醛传感器串口
void ch2oInit();
// 轮询并解析传感器串口数据帧
void ch2oPoll();
// 获取换算后的体积浓度 (ppb)
uint16_t ch2oGetPpb();
// 获取换算后的体积浓度 (ppm)
float ch2oGetPpm();
// 获取质量浓度 (mg/m3)
float ch2oGetMgM3();
// 传感器是否已收到数据且完成 10 秒预热
bool ch2oIsReady();
// 传感器是否在线（未超时）
bool ch2oIsOnline();
