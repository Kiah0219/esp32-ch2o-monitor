#pragma once
#include <Arduino.h>

void ch2oInit();
void ch2oPoll();
uint16_t ch2oGetPpb();
float ch2oGetPpm();
float ch2oGetMgM3();
bool ch2oIsReady();
bool ch2oIsOnline();
