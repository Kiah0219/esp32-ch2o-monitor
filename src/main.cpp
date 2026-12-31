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
  Serial.begin(115200);
  pinMode(PIN_LED_BLUE, OUTPUT);
  digitalWrite(PIN_LED_BLUE, HIGH); // 板载蓝灯高电平熄灭

  buttonInit(PIN_BTN_BOOT);
  powerInit();
  ch2oInit();
  oledInit();
  webInit();
  lastActivityMs = millis();
}

void loop() {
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
    lastActivityMs = millis();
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
        WiFi.setSleep(WIFI_PS_MAX_MODEM);
        WiFi.setTxPower(WIFI_POWER_8_5dBm);
        oledSetPower(false);
      } else {
        WiFi.setSleep(WIFI_PS_NONE);
        WiFi.setTxPower(WIFI_POWER_19_5dBm);
        oledSetPower(true);
      }
    }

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

    if (online) {
      oledPushHistory(ch2oGetPpb());
    }

    // 超标自动唤醒亮屏；电池供电无操作超时自动息屏
    if (online && mgm3 > CH2O_WARN_MGM3) {
      if (!oledIsOn()) oledSetPower(true);
      lastActivityMs = millis();
    } else if (!usbIn && oledIsOn() && (millis() - lastActivityMs >= AUTO_SLEEP_MS)) {
      oledSetPower(false);
    }

    Serial.printf("[CH2O] %u ppb | %.3f ppm | %.3f mg/m3 | Bat: %.2fV (%d%%) | %s | %s\n",
                  ch2oGetPpb(), ch2oGetPpm(), mgm3, batV, batPct,
                  usbIn ? "USB" : "BAT", online ? "OK" : "WAIT/TIMEOUT");

    // 正常状态短闪 35ms，超标长闪 150ms
    if (!alarmMuted && !lowPowerMode) {
      digitalWrite(PIN_LED_BLUE, LOW);
      ledOffMs = millis() + ((online && mgm3 > CH2O_HIGH_MGM3) ? 150 : 35);
    }

    oledRender(unitPpb, alarmMuted, lowPowerMode, batV, batPct, usbIn);
  }
}
