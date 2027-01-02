// ============================================================
// ch2o_sensor.cpp - GB01-CH2O 甲醛传感器串口数据帧解析与浓度换算
// 协议：串口 1，9600 8N1；模块每 ~0.55s 主动上传 9 字节数据帧
// 帧格式：Byte0=0xFF 帧头；Byte1=0x17 表示 CH2O；Byte2=0x04 单位 ug/m3；
//         Byte4~Byte5 为浓度原始值（高字节在前）；Byte1~Byte7 累加取反加一为校验和(Byte8)
// ============================================================
#include "ch2o_sensor.h"
#include "config.h"

static HardwareSerial ch2oSerial(1); // 使用 UART1（UART0 留给串口日志）
static uint16_t s_ugm3 = 0;          // 传感器原始输出质量浓度 (ug/m3)
static bool s_ready = false;         // 是否已收到过有效数据帧
static unsigned long s_lastRxMs = 0; // 最近一次收到有效帧的时间戳

void ch2oInit() {
  // GB01-CH2O 模组默认 9600 8N1 主动上传，每 0.55s 一帧
  ch2oSerial.begin(9600, SERIAL_8N1, PIN_CH2O_RX, PIN_CH2O_TX);
}

void ch2oPoll() {
  // 缓冲区不足 9 字节时直接返回，等待下一帧数据到齐
  while (ch2oSerial.available() >= 9) {
    // 对齐帧头 0xFF，丢弃帧头之前的杂散字节
    if (ch2oSerial.peek() != 0xFF) {
      ch2oSerial.read();
      continue;
    }
    uint8_t buf[9];
    ch2oSerial.readBytes(buf, 9);
    // Byte1=0x17 表示 CH2O，Byte2=0x04 表示单位为 ug/m3
    if (buf[1] != 0x17 || buf[2] != 0x04) continue;

    // 校验和 = (~(Byte1 + ... + Byte7)) + 1
    uint8_t sum = 0;
    for (int i = 1; i < 8; i++) sum += buf[i];
    sum = (~sum) + 1;
    if (sum == buf[8]) {
      // 校验通过：高字节在前拼接浓度值，记录就绪状态与收帧时间
      s_ugm3 = ((uint16_t)buf[4] << 8) | buf[5];
      s_ready = true;
      s_lastRxMs = millis();
    }
  }
}

// 按说明书换算：1000 ug/m3 = 1 mg/m3，1 mg/m3 = 0.746 ppm (746 ppb)
uint16_t ch2oGetPpb() { return (uint16_t)(s_ugm3 * 0.746f + 0.5f); }
float ch2oGetPpm() { return s_ugm3 * 0.000746f; }
float ch2oGetMgM3() { return s_ugm3 / 1000.0f; }

// 开机前 10 秒为传感器预热期
bool ch2oIsReady() { return s_ready && (millis() >= 10000); }
// 预热完成且最近 5 秒内收到过有效帧才视为在线
bool ch2oIsOnline() { return ch2oIsReady() && (millis() - s_lastRxMs < SENSOR_TIMEOUT_MS); }
