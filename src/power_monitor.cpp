#include "power_monitor.h"
#include "config.h"

void powerInit() {
  pinMode(PIN_USB_DET, INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
}

float powerReadBatVoltage() {
  uint32_t sumMv = 0;
  for (int i = 0; i < 8; i++) {
    sumMv += analogReadMilliVolts(PIN_BAT_ADC);
  }
  float avgMv = sumMv / 8.0f;
  return (avgMv * 2.0f) / 1000.0f;
}

int powerCalcBatPercent(float v) {
  if (v >= 4.20f) return 100;
  if (v <= 3.30f) return 0;
  return (int)((v - 3.30f) / (4.20f - 3.30f) * 100.0f);
}

bool powerIsUsbConnected() {
  return digitalRead(PIN_USB_DET) == HIGH;
}
