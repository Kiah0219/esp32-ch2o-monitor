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

#define MIN_HIST_LEN 1440
static uint16_t s_minHist[MIN_HIST_LEN] = {0};
static int s_minHead = 0;
static int s_minTotal = 0;
static uint32_t s_minSum = 0;
static uint8_t s_minCnt = 0;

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
  s_minSum += ppb;
  s_minCnt++;
  if (s_minCnt >= 60) {
    s_minHist[s_minHead] = (uint16_t)((s_minSum + 30) / 60);
    s_minHead = (s_minHead + 1) % MIN_HIST_LEN;
    if (s_minTotal < MIN_HIST_LEN) s_minTotal++;
    s_minSum = 0;
    s_minCnt = 0;
  }
}

uint16_t oledGet1hAvgPpb() {
  if (s_minTotal == 0) {
    return (s_minCnt > 0) ? (uint16_t)(s_minSum / s_minCnt) : 0;
  }
  int n = (s_minTotal < 60) ? s_minTotal : 60;
  uint32_t sum = 0;
  for (int i = 0; i < n; i++) {
    int idx = (s_minHead - 1 - i + MIN_HIST_LEN) % MIN_HIST_LEN;
    sum += s_minHist[idx];
  }
  return (uint16_t)((sum + n / 2) / n);
}

String oledGetHistoryJson(uint8_t hours) {
  if (hours != 5 && hours != 12 && hours != 24) hours = 1;
  int reqMins = hours * 60;
  int avail = (s_minTotal < reqMins) ? s_minTotal : reqMins;
  int step = (int)hours;

  String pts = "[";
  String ma = "[";
  if (avail == 0) {
    if (s_minCnt > 0) {
      uint16_t cur = (uint16_t)(s_minSum / s_minCnt);
      pts += String(cur);
      ma += String(cur);
    }
  } else {
    int startOffset = avail - 1;
    bool first = true;
    for (int off = startOffset; off >= 0; off -= step) {
      int cnt = 0;
      uint32_t sum = 0;
      for (int k = 0; k < step && (off - k) >= 0; k++) {
        int idx = (s_minHead - 1 - (off - k) + MIN_HIST_LEN) % MIN_HIST_LEN;
        sum += s_minHist[idx];
        cnt++;
      }
      uint16_t ptVal = (uint16_t)((sum + cnt / 2) / cnt);

      // 计算该时间点对应的过去 1 小时(60分钟)滑动均值
      int maCnt = 0;
      uint32_t maSum = 0;
      for (int k = 0; k < 60 && (off + k) < s_minTotal; k++) {
        int idx = (s_minHead - 1 - (off + k) + MIN_HIST_LEN) % MIN_HIST_LEN;
        maSum += s_minHist[idx];
        maCnt++;
      }
      uint16_t maVal = (maCnt > 0) ? (uint16_t)((maSum + maCnt / 2) / maCnt) : ptVal;

      if (!first) {
        pts += ",";
        ma += ",";
      }
      pts += String(ptVal);
      ma += String(maVal);
      first = false;
    }
  }
  pts += "]";
  ma += "]";

  String json = "{\"h\":" + String(hours) +
                ",\"avg1h_ppb\":" + String(oledGet1hAvgPpb()) +
                ",\"pts\":" + pts +
                ",\"ma\":" + ma + "}";
  return json;
}

void oledRender(bool unitPpb, bool muted, bool lowPower, float batV, int batPct, bool usbIn) {
  if (!s_oledOn) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // 1. 顶部状态栏：供电 + 网络徽章 + 静音 + 图形电池
  bool wifiOk = (WiFi.status() == WL_CONNECTED);
  if (!usbIn && batV < LOW_BAT_VOLT && ((millis() / 500) % 2 == 0)) {
    display.fillRoundRect(0, 0, 56, 10, 2, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(4, 1);
    display.print("LOW BAT!");
    display.setTextColor(SSD1306_WHITE);
  } else {
    display.setCursor(0, 1);
    display.print(usbIn ? "USB" : "BAT");

    const char* netTag = lowPower ? "LP" : (wifiOk ? "W" : "A");
    int tagW = lowPower ? 16 : 11;
    display.fillRoundRect(22, 0, tagW, 10, 2, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(25, 1);
    display.print(netTag);
    display.setTextColor(SSD1306_WHITE);

    if (muted) {
      display.setCursor(42, 1);
      display.print("M");
    }
  }

  // 图形电池图标 + 电量百分比
  display.drawRect(76, 1, 16, 8, SSD1306_WHITE);
  display.fillRect(92, 3, 2, 4, SSD1306_WHITE);
  int fillW = (batPct * 12) / 100;
  if (fillW > 0) {
    display.fillRect(78, 3, fillW, 4, SSD1306_WHITE);
  }
  display.setCursor(98, 1);
  display.printf("%3d%%", batPct);
  display.drawFastHLine(0, 11, 128, SSD1306_WHITE);

  // 2. 单位与 1h 均线小字行
  bool ready = ch2oIsReady();
  bool online = ch2oIsOnline();
  uint16_t ppb = ch2oGetPpb();
  float mgm3 = ch2oGetMgM3();
  uint16_t avgPpb = oledGet1hAvgPpb();

  display.setCursor(0, 13);
  display.print(unitPpb ? "CH2O ppb" : "CH2O mg/m3");
  char avgStr[16];
  if (unitPpb) {
    snprintf(avgStr, sizeof(avgStr), "1h:%u", avgPpb);
  } else {
    snprintf(avgStr, sizeof(avgStr), "1h:%.3f", avgPpb / 746.0f);
  }
  int avgX = 128 - (int)strlen(avgStr) * 6;
  display.setCursor(avgX, 13);
  display.print(avgStr);

  // 3. 中央超大号浓度数值 (Size 3, 居中)
  char valStr[16];
  if (!ready) {
    snprintf(valStr, sizeof(valStr), "WAIT...");
  } else if (!online) {
    snprintf(valStr, sizeof(valStr), "OFFLINE");
  } else if (unitPpb) {
    snprintf(valStr, sizeof(valStr), "%u", ppb);
  } else {
    snprintf(valStr, sizeof(valStr), "%.3f", mgm3);
  }
  display.setTextSize(3);
  int valX = (128 - (int)strlen(valStr) * 18) / 2;
  if (valX < 0) valX = 0;
  display.setCursor(valX, 22);
  display.print(valStr);

  // 3.5 安全浓度进度条 (0 ~ 0.16 mg/m3, 0.08 处为中线警戒刻度)
  display.drawRect(0, 47, 128, 4, SSD1306_WHITE);
  if (ready && online) {
    int barW = (int)((mgm3 / 0.16f) * 124.0f);
    if (barW > 124) barW = 124;
    if (barW > 0) {
      display.fillRect(2, 48, barW, 2, SSD1306_WHITE);
    }
  }
  display.drawFastVLine(64, 46, 6, SSD1306_WHITE);

  // 4. 底部反色状态徽章 + 右下角时间
  display.setTextSize(1);
  const char* stStr = "Normal";
  if (!ready) stStr = "Warming";
  else if (!online) stStr = "Offline";
  else if (mgm3 > CH2O_HIGH_MGM3) stStr = "HIGH !!";
  else if (mgm3 > CH2O_WARN_MGM3) stStr = "Warning";

  display.fillRoundRect(0, 53, 54, 11, 3, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK);
  int stX = (54 - (int)strlen(stStr) * 6) / 2;
  display.setCursor(stX, 55);
  display.print(stStr);
  display.setTextColor(SSD1306_WHITE);

  struct tm ti;
  display.setCursor(78, 55);
  if (getLocalTime(&ti, 0) && ti.tm_year > 120) {
    display.printf("%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
  } else {
    unsigned long sec = millis() / 1000;
    display.printf("%02lu:%02lu:%02lu", (sec / 3600) % 24, (sec % 3600) / 60, sec % 60);
  }

  display.display();
}
