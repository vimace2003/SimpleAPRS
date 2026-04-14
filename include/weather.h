// ============================================================
// SimpleAPRS - weather.h
// Módulo OpenWeatherMap API + Alertas INMET
// ============================================================
#ifndef WEATHER_H
#define WEATHER_H

#include "config.h"

void weatherInit();
bool weatherFetch(AppConfig &cfg);
bool weatherFetchAlerts(AppConfig &cfg);
WeatherData& getWeatherData();
AlertData& getAlertData();
String weatherWindDirection(int degrees);
String weatherDescriptionPT(int weatherId);
String getActiveAlertComment();

// ── QRA Locator (Maidenhead) ────────────────────────────────
String calcMaidenhead(float lat, float lon);

// ── Tendência barométrica ───────────────────────────────────
void   pressureTrendUpdate(float pressureHpa);
int    getPressureTrend();        // -1=descendo, 0=estável, 1=subindo
String getPressureTrendArrow();   // "↓" "→" "↑"
float  getPressureTrendDelta();   // hPa delta nos últimos 30 min

#endif // WEATHER_H
