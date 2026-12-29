#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "ch2o_sensor.h"
#include "power_monitor.h"
#include "oled_ui.h"
#include "button_handler.h"
#include "web_server.h"
#include "mqtt_ha.h"

static uint8_t displayPage = 0;
static uint8_t menuIdx = 0;
static bool unitPpb = false;
static bool alarmMuted = false;
static bool lowPowerMode = false;
static unsigned long lastSampleMs = 0;
static unsigned long lastActivityMs = 0;
static unsigned long ledOffMs = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_BLUE, OUTPUT);
  digitalWrite(PIN_LED_BLUE, HIGH);

  buttonInit(PIN_BTN_BOOT);
  powerInit();
  ch2oInit();
  oledInit();
  webInit();
  mqttInit();
  lastActivityMs = millis();
}

void loop() {
  ch2oPoll();
  webLoop();
  mqttLoop();

  if (ledOffMs > 0 && millis() >= ledOffMs) {
    digitalWrite(PIN_LED_BLUE, HIGH);
    ledOffMs = 0;
  }

  ButtonEvent ev = buttonPoll();
  if (ev != BTN_NONE) {
    lastActivityMs = millis();
    if (!oledIsOn()) {
      oledSetPower(true);
    } else if (ev == BTN_SINGLE_CLICK) {
      if (displayPage == 4) {
        menuIdx = (menuIdx + 1) % 5; // 菜单内：单击向下选择
      } else {
        displayPage = (displayPage + 1) % 4; // 仅在 P1~P4 间翻页，不进设置页
      }
    } else if (ev == BTN_DOUBLE_CLICK) {
      if (displayPage == 4) {
        if (menuIdx == 0) unitPpb = !unitPpb;
        else if (menuIdx == 1) alarmMuted = !alarmMuted;
        else if (menuIdx == 2) oledSetPower(false);
        else if (menuIdx == 3) webResetWiFi();
        else displayPage = 0;
      } else {
        displayPage = 4;
        menuIdx = 0;
      }
    } else if (ev == BTN_LONG_PRESS) {
      alarmMuted = !alarmMuted;
    } else if (ev == BTN_TRIPLE_CLICK) {
      lowPowerMode = !lowPowerMode;
      if (lowPowerMode) {
        WiFi.setSleep(WIFI_PS_MAX_MODEM);
        WiFi.setTxPower(WIFI_POWER_8_5dBm);
        oledSetPower(false); // 息屏省电，Wi-Fi 保持低功耗连接
      } else {
        WiFi.setSleep(WIFI_PS_NONE);
        WiFi.setTxPower(WIFI_POWER_19_5dBm);
        oledSetPower(true);
      }
    }

    if (oledIsOn()) {
      float batV = powerReadBatVoltage();
      oledRender(displayPage, menuIdx, unitPpb, alarmMuted, lowPowerMode, batV, powerCalcBatPercent(batV), powerIsUsbConnected());
    }
  }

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

    if (online && mgm3 > CH2O_WARN_MGM3) {
      if (!oledIsOn()) oledSetPower(true);
      lastActivityMs = millis();
    } else if (!usbIn && oledIsOn() && (millis() - lastActivityMs >= AUTO_SLEEP_MS)) {
      oledSetPower(false);
    }

    Serial.printf("[CH2O] %u ppb | %.3f ppm | %.3f mg/m3 | Bat: %.2fV (%d%%) | %s | %s\n",
                  ch2oGetPpb(), ch2oGetPpm(), mgm3, batV, batPct,
                  usbIn ? "USB" : "BAT", online ? "OK" : "WAIT/TIMEOUT");

    if (!alarmMuted && !lowPowerMode) {
      digitalWrite(PIN_LED_BLUE, LOW);
      ledOffMs = millis() + ((online && mgm3 > CH2O_HIGH_MGM3) ? 150 : 35);
    }

    oledRender(displayPage, menuIdx, unitPpb, alarmMuted, lowPowerMode, batV, batPct, usbIn);
  }
}
