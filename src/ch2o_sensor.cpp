#include "ch2o_sensor.h"
#include "config.h"

static HardwareSerial ch2oSerial(1);
static uint16_t s_ppb = 0;
static bool s_ready = false;
static unsigned long s_lastRxMs = 0;

void ch2oInit() {
  ch2oSerial.begin(9600, SERIAL_8N1, PIN_CH2O_RX, PIN_CH2O_TX);
}

void ch2oPoll() {
  while (ch2oSerial.available() >= 9) {
    if (ch2oSerial.peek() != 0xFF) {
      ch2oSerial.read();
      continue;
    }
    uint8_t buf[9];
    ch2oSerial.readBytes(buf, 9);
    if (buf[1] != 0x17) continue;

    uint8_t sum = 0;
    for (int i = 1; i < 8; i++) sum += buf[i];
    sum = (~sum) + 1;
    if (sum == buf[8]) {
      s_ppb = ((uint16_t)buf[4] << 8) | buf[5];
      s_ready = true;
      s_lastRxMs = millis();
    }
  }
}

uint16_t ch2oGetPpb() { return s_ppb; }
float ch2oGetPpm() { return s_ppb / 1000.0f; }
float ch2oGetMgM3() { return s_ppb * 0.00125f; }
bool ch2oIsReady() { return s_ready; }
bool ch2oIsOnline() { return s_ready && (millis() - s_lastRxMs < SENSOR_TIMEOUT_MS); }
