#pragma once
#include <Arduino.h>

// 初始化 Wi-Fi (AP+STA) 与 HTTP Web 服务
void webInit();
// 处理 Web 请求及 Wi-Fi 断线自动重开热点兜底
void webLoop();
// 清除保存的 Wi-Fi 凭据并重启
void webResetWiFi();
