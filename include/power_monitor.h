#pragma once
#include <Arduino.h>

void powerInit();
float powerReadBatVoltage();
int powerCalcBatPercent(float voltage);
bool powerIsUsbConnected();
