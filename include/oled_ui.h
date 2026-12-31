#pragma once
#include <Arduino.h>

// 初始化 OLED 屏幕并显示开机界面
void oledInit();
// 控制 OLED 亮屏 / 息屏
void oledSetPower(bool on);
// 查询 OLED 当前是否亮屏
bool oledIsOn();
// 写入每秒采样值，累计每分钟均值到 24 小时环形缓存
void oledPushHistory(uint16_t ppb);
// 获取最近 1 小时（60 分钟）平均浓度 (ppb)
uint16_t oledGet1hAvgPpb();
// 生成指定小时数 (1/5/12/24) 的历史浓度与 1h MA 均线 JSON
String oledGetHistoryJson(uint8_t hours);
// 渲染主界面
void oledRender(bool unitPpb, bool muted, bool lowPower, float batV, int batPct, bool usbIn);
