// ============================================================
// main.cpp - 程序入口：初始化各模块并驱动主循环
// 主循环负责：传感器轮询、Web 服务、按键手势、每秒采样刷新、
// 电源/超标/低功耗状态下的 OLED 与指示灯控制
// ============================================================
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "ch2o_sensor.h"
#include "power_monitor.h"
#include "oled_ui.h"
#include "button_handler.h"
#include "web_server.h"

static bool unitPpb = false;           // 显示单位：false=mg/m3, true=ppb
static bool alarmMuted = false;        // 指示灯静音标志
static bool lowPowerMode = false;      // 低功耗模式标志
static unsigned long lastSampleMs = 0; // 上次 1 秒周期处理时间戳
static unsigned long lastActivityMs = 0; // 上次交互/超标唤醒时间戳
static unsigned long ledOffMs = 0;     // 蓝灯熄灭时间戳

void setup() {
  // 初始化调试串口与板载蓝灯（高电平熄灭）
  Serial.begin(115200);
  pinMode(PIN_LED_BLUE, OUTPUT);
  digitalWrite(PIN_LED_BLUE, HIGH); // 板载蓝灯高电平熄灭

  // 按依赖顺序初始化各功能模块
  buttonInit(PIN_BTN_BOOT);
  powerInit();
  ch2oInit();
  oledInit();
  webInit();
  lastActivityMs = millis(); // 以启动时刻作为无操作计时起点
}

void loop() {
  // 传感器串口解析与 Web 请求处理需要每圈都检查，保持非阻塞
  ch2oPoll();
  webLoop();

  // 非阻塞关闭板载蓝灯脉冲
  if (ledOffMs > 0 && millis() >= ledOffMs) {
    digitalWrite(PIN_LED_BLUE, HIGH);
    ledOffMs = 0;
  }

  // 处理按键手势
  ButtonEvent ev = buttonPoll();
  if (ev != BTN_NONE) {
    lastActivityMs = millis(); // 任意按键都算一次操作，重置自动息屏计时
    if (!oledIsOn()) {
      oledSetPower(true); // 息屏状态下任意按键先唤醒屏幕
    } else if (ev == BTN_SINGLE_CLICK) {
      unitPpb = !unitPpb; // 单击切换单位
    } else if (ev == BTN_DOUBLE_CLICK) {
      oledSetPower(false); // 双击手动息屏
    } else if (ev == BTN_LONG_PRESS) {
      alarmMuted = !alarmMuted; // 长按切换静音
    } else if (ev == BTN_TRIPLE_CLICK) {
      // 三击切换 Wi-Fi 低功耗模式并息屏/亮屏
      lowPowerMode = !lowPowerMode;
      if (lowPowerMode) {
        WiFi.setSleep(WIFI_PS_MAX_MODEM); // 开启 Modem-sleep 降低 Wi-Fi 功耗
        WiFi.setTxPower(WIFI_POWER_8_5dBm); // 降低发射功率
        oledSetPower(false);
      } else {
        WiFi.setSleep(WIFI_PS_NONE); // 恢复全速响应
        WiFi.setTxPower(WIFI_POWER_19_5dBm);
        oledSetPower(true);
      }
    }

    // 若屏幕处于亮屏状态，立即刷新一次界面以响应本次手势
    if (oledIsOn()) {
      float batV = powerReadBatVoltage();
      oledRender(unitPpb, alarmMuted, lowPowerMode, batV, powerCalcBatPercent(batV), powerIsUsbConnected());
    }
  }

  // 每 1 秒采样刷新一次屏幕、历史缓存和串口日志
  if (millis() - lastSampleMs >= 1000) {
    lastSampleMs = millis();
    float batV = powerReadBatVoltage();
    int batPct = powerCalcBatPercent(batV);
    bool usbIn = powerIsUsbConnected();
    bool online = ch2oIsOnline();
    float mgm3 = ch2oGetMgM3();

    // 传感器在线才把当前 ppb 计入分钟历史缓存
    if (online) {
      oledPushHistory(ch2oGetPpb());
    }

    // 超标自动唤醒亮屏；电池供电无操作超时自动息屏
    if (online && mgm3 > CH2O_WARN_MGM3) {
      if (!oledIsOn()) oledSetPower(true);
      lastActivityMs = millis(); // 持续超标期间保持亮屏
    } else if (!usbIn && oledIsOn() && (millis() - lastActivityMs >= AUTO_SLEEP_MS)) {
      oledSetPower(false);
    }

    // 串口输出一行监控日志，便于调试与日志抓取
    Serial.printf("[CH2O] %u ppb | %.3f ppm | %.3f mg/m3 | Bat: %.2fV (%d%%) | %s | %s\n",
                  ch2oGetPpb(), ch2oGetPpm(), mgm3, batV, batPct,
                  usbIn ? "USB" : "BAT", online ? "OK" : "WAIT/TIMEOUT");

    // 正常状态短闪 35ms，超标长闪 150ms（静音或低功耗模式下不闪灯）
    if (!alarmMuted && !lowPowerMode) {
      digitalWrite(PIN_LED_BLUE, LOW); // 低电平点亮蓝灯
      ledOffMs = millis() + ((online && mgm3 > CH2O_HIGH_MGM3) ? 150 : 35);
    }

    // 刷新 OLED 主界面
    oledRender(unitPpb, alarmMuted, lowPowerMode, batV, batPct, usbIn);
  }
}
