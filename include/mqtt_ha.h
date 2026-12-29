#pragma once
#include <Arduino.h>

void mqttInit();
void mqttLoop();
void mqttSaveConfig(const String& host, uint16_t port, const String& user, const String& pass);
String mqttGetHost();
uint16_t mqttGetPort();
String mqttGetUser();
bool mqttIsConnected();
