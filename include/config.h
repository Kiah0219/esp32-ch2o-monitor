#pragma once

// ================= 引脚定义 =================
#define PIN_CH2O_RX       4   // ESP32 RX <- 传感器 TX
#define PIN_CH2O_TX       5   // ESP32 TX -> 传感器 RX
#define PIN_OLED_SDA      6
#define PIN_OLED_SCL      7
#define PIN_LED_BLUE      8   // 板载蓝灯 (低电平点亮)
#define PIN_BTN_BOOT      9   // 板载 BOOT 键 (按下为低电平)
#define PIN_USB_DET       10  // USB 检测 (经 100k+100k 分压)
#define PIN_BAT_ADC       0   // 电池电压 ADC (经 100k+100k 分压)

// ================= 屏幕与阈值 =================
#define SCREEN_WIDTH      128
#define SCREEN_HEIGHT     64
#define OLED_ADDR         0x3C

#define CH2O_WARN_MGM3    0.06f
#define CH2O_HIGH_MGM3    0.08f
#define SENSOR_TIMEOUT_MS 5000
#define AUTO_SLEEP_MS     30000
#define LOW_BAT_VOLT      3.40f

// ================= Wi-Fi 配置 =================
#define AP_SSID           "CH2O-Monitor"
#define AP_PASS           "12345678"
#define STA_SSID          "你的WiFi名称"
#define STA_PASS          "你的WiFi密码"
