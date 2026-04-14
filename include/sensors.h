// ============================================================
// SimpleAPRS - sensors.h
// Módulo de leitura do DHT21 (AM2301)
// ============================================================
#ifndef SENSORS_H
#define SENSORS_H

#include "config.h"

void sensorsInit();
void sensorsRead();
SensorData& getSensorData();
void sensorsResetMinMax();
String getComfortEmoji();

#endif // SENSORS_H
