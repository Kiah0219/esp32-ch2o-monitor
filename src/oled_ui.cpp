#include "oled_ui.h"
#include "config.h"
#include "ch2o_sensor.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <time.h>

static Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
static bool s_oledOn = true;

#define HIST_LEN 60
static uint16_t s_hist[HIST_LEN] = {0};

void oledInit() {
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED init failed!");
    return;
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 22);
  display.println("CH2O Monitor V2.1");
  display.setCursor(16, 36);
  display.println("WiFi: CH2O-Monitor");
  display.display();
}

void oledSetPower(bool on) {
  s_oledOn = on;
  display.ssd1306_command(on ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF);
}

bool oledIsOn() {
  return s_oledOn;
}

void oledPushHistory(uint16_t ppb) {
  for (int i = 0; i < HIST_LEN - 1; i++) {
    s_hist[i] = s_hist[i + 1];
  }
  s_hist[HIST_LEN - 1] = ppb;
}

void oledRender(uint8_t page, uint8_t menuIdx, bool unitPpb, bool muted, bool lowPower, float batV, int batPct, bool usbIn) {
  if (!s_oledOn) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // 顶部状态栏 (W=已连WiFi, A=热点模式)
  bool wifiOk = (WiFi.status() == WL_CONNECTED);
  display.setTextSize(1);
  display.setCursor(0, 0);
  if (!usbIn && batV < LOW_BAT_VOLT && ((millis() / 500) % 2 == 0)) {
    display.print("LOW BAT!");
  } else {
    display.print(usbIn ? "USB" : "BAT");
    display.setCursor(22, 0);
    display.printf("P%d", page + 1);
    display.setCursor(38, 0);
    display.print(lowPower ? "LP" : (wifiOk ? "W" : "A"));
    if (muted) {
      display.setCursor(52, 0);
      display.print("M");
    }
  }
  display.setCursor(66, 0);
  display.printf("%.2fV %d%%", batV, batPct);
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  bool ready = ch2oIsReady();
  bool online = ch2oIsOnline();
  uint16_t ppb = ch2oGetPpb();
  float mgm3 = ch2oGetMgM3();

  if (page == 0) {
    display.setCursor(0, 15);
    display.print(unitPpb ? "CH2O (ppb)" : "CH2O (mg/m3)");
    display.setTextSize(2);
    display.setCursor(0, 28);
    if (!ready) {
      display.print("WAIT...");
    } else if (!online) {
      display.print("OFFLINE");
    } else if (unitPpb) {
      display.printf("%u", ppb);
    } else {
      display.printf("%.3f", mgm3);
    }

    display.setTextSize(1);
    display.setCursor(0, 54);
    if (!ready) {
      display.print("Warming..");
    } else if (!online) {
      display.print("Offline");
    } else if (mgm3 > CH2O_HIGH_MGM3) {
      display.print("HIGH (!)");
    } else if (mgm3 > CH2O_WARN_MGM3) {
      display.print("Warning");
    } else {
      display.print("Normal");
    }

    // 主页右下角显示时间 (联网后显示北京时间，未联网显示开机计时)
    struct tm ti;
    display.setCursor(76, 54);
    if (getLocalTime(&ti, 0) && ti.tm_year > 120) {
      display.printf("%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
    } else {
      unsigned long sec = millis() / 1000;
      display.printf("%02lu:%02lu:%02lu", (sec / 3600) % 24, (sec % 3600) / 60, sec % 60);
    }
  } else if (page == 1) {
    display.setCursor(0, 16);
    display.printf("PPB: %u ppb", ppb);
    display.setCursor(0, 30);
    display.printf("PPM: %.3f ppm", ch2oGetPpm());
    display.setCursor(0, 44);
    display.printf("Sensor: %s", online ? "Online" : "Timeout");
  } else if (page == 2) {
    if (wifiOk) {
      display.setCursor(0, 14);
      display.print("Mode: STA (WiFi)");
      display.setCursor(0, 26);
      display.printf("SSID: %s", WiFi.SSID().c_str());
      display.setCursor(0, 38);
      display.printf("IP  : %s", WiFi.localIP().toString().c_str());
      unsigned long sec = millis() / 1000;
      display.setCursor(0, 50);
      display.printf("Up  : %02lu:%02lu:%02lu", sec / 3600, (sec % 3600) / 60, sec % 60);
    } else {
      display.setCursor(0, 14);
      display.print("Mode: AP (Hotspot)");
      display.setCursor(0, 26);
      display.printf("SSID: %s", AP_SSID);
      display.setCursor(0, 38);
      display.printf("Pass: %s", AP_PASS);
      display.setCursor(0, 50);
      display.print("IP  : 192.168.4.1");
    }
  } else if (page == 3) {
    uint16_t realMax = 0;
    for (int i = 0; i < HIST_LEN; i++) {
      if (s_hist[i] > realMax) realMax = s_hist[i];
    }
    uint16_t scaleMax = (realMax > 100) ? realMax : 100;
    display.setCursor(0, 13);
    display.printf("60s Trend (Max:%u)", realMax);
    display.drawRect(0, 23, 128, 40, SSD1306_WHITE);
    for (int i = 0; i < HIST_LEN - 1; i++) {
      int x1 = 2 + (i * 124) / (HIST_LEN - 1);
      int x2 = 2 + ((i + 1) * 124) / (HIST_LEN - 1);
      int y1 = 61 - (int)((s_hist[i] * 36L) / scaleMax);
      int y2 = 61 - (int)((s_hist[i + 1] * 36L) / scaleMax);
      display.drawLine(x1, y1, x2, y2, SSD1306_WHITE);
    }
  } else {
    // 第 5 页：大字设置菜单 (单击切换选项，双击确认)
    const char* items[5] = {
      unitPpb ? "Unit:ppb" : "Unit:mg/m3",
      muted   ? "Mute: ON" : "Mute: OFF",
      "ScreenOff",
      "ResetWiFi",
      "Exit Menu"
    };
    display.setTextSize(1);
    display.setCursor(0, 14);
    display.printf("Menu (%d/5)", menuIdx + 1);
    display.setTextSize(2);
    display.setCursor(0, 30);
    display.print(items[menuIdx]);
    display.setTextSize(1);
    display.setCursor(0, 54);
    display.print("1x:Next   2x:Confirm");
  }

  display.display();
}
