// ============================================================
// SimpleAPRS - display.h
// Módulo LCD 16x2 I2C
// ============================================================
#ifndef DISPLAY_H
#define DISPLAY_H

#include "config.h"

void displayInit();
void displaySetConfig(AppConfig *cfg);
void displayUpdate();
void displayNextScreen();
void displaySetBacklight(bool on);
void displayShowMessage(const char* line1, const char* line2, int durationMs = 2000);
int  displayGetCurrentScreen();

#endif // DISPLAY_H
