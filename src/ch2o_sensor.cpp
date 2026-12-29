#include "ch2o_sensor.h"
#include "config.h"

static HardwareSerial ch2oSerial(1);
static uint16_t s_ugm3 = 0;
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
    if (buf[1] != 0x17 || buf[2] != 0x04) continue;

    uint8_t sum = 0;
    for (int i = 1; i < 8; i++) sum += buf[i];
    sum = (~sum) + 1;
    if (sum == buf[8]) {
      s_ugm3 = ((uint16_t)buf[4] << 8) | buf[5];
      s_ready = true;
      s_lastRxMs = millis();
    }
  }
}

uint16_t ch2oGetPpb() { return (uint16_t)(s_ugm3 * 0.746f + 0.5f); }
float ch2oGetPpm() { return s_ugm3 * 0.000746f; }
float ch2oGetMgM3() { return s_ugm3 / 1000.0f; }
bool ch2oIsReady() { return s_ready && (millis() >= 10000); }
bool ch2oIsOnline() { return ch2oIsReady() && (millis() - s_lastRxMs < SENSOR_TIMEOUT_MS); }
