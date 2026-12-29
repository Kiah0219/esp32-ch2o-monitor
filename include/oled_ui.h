#pragma once
#include <Arduino.h>

void oledInit();
void oledSetPower(bool on);
bool oledIsOn();
void oledPushHistory(uint16_t ppb);
void oledRender(uint8_t page, uint8_t menuIdx, bool unitPpb, bool muted, bool lowPower, float batV, int batPct, bool usbIn);
