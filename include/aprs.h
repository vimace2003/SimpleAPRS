// ============================================================
// SimpleAPRS - aprs.h
// Módulo APRS-IS
// ============================================================
#ifndef APRS_H
#define APRS_H

#include "config.h"

void aprsInit(AppConfig &cfg);
bool aprsSendWeather(AppConfig &cfg, SensorData &data, WeatherData &wx);
bool aprsSendExtraBeacons(AppConfig &cfg);
bool aprsIsConnected();
String aprsGetLastPacket();
unsigned long aprsGetLastSendTime();
int aprsGetSendCount();
String aprsGetStatus();

#endif // APRS_H
