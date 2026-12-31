#include "power_monitor.h"
#include "config.h"

void powerInit() {
  pinMode(PIN_USB_DET, INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db); // 11dB 衰减适配 0~3.1V 采样
}

float powerReadBatVoltage() {
  // 8 次采样平均并按 100k+100k 分压还原实际电池电压
  uint32_t sumMv = 0;
  for (int i = 0; i < 8; i++) {
    sumMv += analogReadMilliVolts(PIN_BAT_ADC);
  }
  float avgMv = sumMv / 8.0f;
  return (avgMv * 2.0f) / 1000.0f;
}

int powerCalcBatPercent(float v) {
  // 按单节锂电池 3.30V~4.20V 线性估算电量百分比
  if (v >= 4.20f) return 100;
  if (v <= 3.30f) return 0;
  return (int)((v - 3.30f) / (4.20f - 3.30f) * 100.0f);
}

bool powerIsUsbConnected() {
  return digitalRead(PIN_USB_DET) == HIGH;
}
