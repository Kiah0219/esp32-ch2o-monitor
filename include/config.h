#pragma once

// ================= 引脚定义 =================
#define PIN_CH2O_RX       4   // ESP32 RX <- 传感器 TX
#define PIN_CH2O_TX       5   // ESP32 TX -> 传感器 RX
#define PIN_OLED_SDA      6   // OLED I2C 数据线
#define PIN_OLED_SCL      7   // OLED I2C 时钟线
#define PIN_LED_BLUE      8   // 板载蓝灯 (低电平点亮)
#define PIN_BTN_BOOT      9   // 板载 BOOT 键 (按下为低电平)
#define PIN_USB_DET       10  // USB 检测 (经 100k+100k 分压)
#define PIN_BAT_ADC       0   // 电池电压 ADC (经 100k+100k 分压)

// ================= 屏幕与阈值 =================
#define SCREEN_WIDTH      128 // OLED 像素宽度
#define SCREEN_HEIGHT     64  // OLED 像素高度
#define OLED_ADDR         0x3C // SSD1306 I2C 地址

#define CH2O_WARN_MGM3    0.06f // 警告阈值 (mg/m3)，超过后自动唤醒屏幕
#define CH2O_HIGH_MGM3    0.08f // 超标阈值 (mg/m3)，对应国标限值 0.080
#define SENSOR_TIMEOUT_MS 5000  // 超过 5s 未收到有效帧判定传感器离线
#define AUTO_SLEEP_MS     30000 // 电池供电无操作 30s 自动息屏
#define LOW_BAT_VOLT      3.40f // 低电量提示阈值 (V)

// ================= Wi-Fi 配置 =================
#define AP_SSID           "CH2O-Monitor" // 配网热点名称
#define AP_PASS           "12345678"     // 配网热点密码
// 编译期默认 STA 凭据；保持占位符时不会自动连接，改配网页面写入的凭据优先
#define STA_SSID          "你的WiFi名称"
#define STA_PASS          "你的WiFi密码"
