// ============================================================
// SimpleAPRS - display.cpp
// LCD 16x2 I2C com múltiplas telas rotativas
// ============================================================
#include "display.h"
#include "sensors.h"
#include "aprs.h"
#include "weather.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP8266WiFi.h>

static LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);
static AppConfig *pDispCfg = nullptr;
static int currentScreen = 0;
static unsigned long lastRotateTime = 0;
static unsigned long rotateIntervalMs = LCD_AUTO_ROTATE_INTERVAL;
static bool messageShowing = false;
static unsigned long messageEndTime = 0;

// Caracteres customizados
static byte charThermo[8]  = {0x04,0x0A,0x0A,0x0E,0x0E,0x1F,0x1F,0x0E};
static byte charDrop[8]    = {0x04,0x04,0x0A,0x0A,0x11,0x11,0x11,0x0E};
static byte charSun[8]     = {0x00,0x15,0x0E,0x1F,0x0E,0x15,0x00,0x00};
static byte charWifi[8]    = {0x00,0x0E,0x11,0x04,0x0A,0x00,0x04,0x00};
static byte charUp[8]      = {0x04,0x0E,0x1F,0x04,0x04,0x04,0x04,0x00};
static byte charDown[8]    = {0x04,0x04,0x04,0x04,0x1F,0x0E,0x04,0x00};
static byte charHeart[8]   = {0x00,0x0A,0x1F,0x1F,0x0E,0x04,0x00,0x00};
static byte charAntenna[8] = {0x0E,0x0E,0x04,0x1F,0x04,0x04,0x04,0x04};

void displaySetConfig(AppConfig *cfg) {
    pDispCfg = cfg;
}

void displayInit() {
    Wire.begin(PIN_SDA, PIN_SCL);
    lcd.init();
    lcd.backlight();

    // Registra caracteres customizados
    lcd.createChar(0, charThermo);
    lcd.createChar(1, charDrop);
    lcd.createChar(2, charSun);
    lcd.createChar(3, charWifi);
    lcd.createChar(4, charUp);
    lcd.createChar(5, charDown);
    lcd.createChar(6, charHeart);
    lcd.createChar(7, charAntenna);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(" SimpleAPRS WX  ");
    lcd.setCursor(0, 1);
    lcd.print("  Iniciando ");
    lcd.write(6); // coração
    lcd.print("   ");

    Serial.println(F("[LCD] Display 16x2 I2C inicializado"));
}

// ── Tela 0: Temperatura + Umidade (principal) ──────────────
static void drawScreen0() {
    SensorData &d = getSensorData();
    lcd.setCursor(0, 0);
    lcd.write(0); // termômetro
    if (d.valid) {
        char buf[17];
        snprintf(buf, sizeof(buf), "Temp: %5.1f%cC  ", d.temperature, 223);
        lcd.print(buf);
    } else {
        lcd.print(" Temp: --.-  C  ");
    }
    lcd.setCursor(0, 1);
    lcd.write(1); // gota
    if (d.valid) {
        char buf[17];
        snprintf(buf, sizeof(buf), "Umid: %5.1f%%   ", d.humidity);
        lcd.print(buf);
    } else {
        lcd.print(" Umid: --.-%    ");
    }
}

// ── Tela 1: Heat Index + Dew Point ─────────────────────────
static void drawScreen1() {
    SensorData &d = getSensorData();
    lcd.setCursor(0, 0);
    lcd.write(2); // sol
    if (d.valid) {
        char buf[17];
        snprintf(buf, sizeof(buf), "HeatIdx:%5.1f%cC", d.heatIndex, 223);
        lcd.print(buf);
    } else {
        lcd.print(" HeatIdx: --.- C");
    }
    lcd.setCursor(0, 1);
    lcd.write(1); // gota
    if (d.valid) {
        char buf[17];
        snprintf(buf, sizeof(buf), "DewPt:  %5.1f%cC", d.dewPoint, 223);
        lcd.print(buf);
    } else {
        lcd.print(" DewPt:  --.- C ");
    }
}

// ── Tela 2: Conforto Térmico ────────────────────────────────
static void drawScreen2() {
    SensorData &d = getSensorData();
    lcd.setCursor(0, 0);
    lcd.write(6); // coração
    lcd.print(" Conforto:      ");
    lcd.setCursor(0, 1);
    if (d.valid) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%-16s", d.comfortLevel.c_str());
        lcd.print(buf);
    } else {
        lcd.print("  Aguardando... ");
    }
}

// ── Tela 3: Min/Max ────────────────────────────────────────
static void drawScreen3() {
    SensorData &d = getSensorData();
    lcd.setCursor(0, 0);
    lcd.write(5); // seta baixo
    if (d.valid && d.tempMin < 900) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%5.1f%cC", d.tempMin, 223);
        lcd.print(buf);
    } else {
        lcd.print("--.-C");
    }
    lcd.print(" ");
    lcd.write(4); // seta cima
    if (d.valid && d.tempMax > -900) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%5.1f%cC", d.tempMax, 223);
        lcd.print(buf);
    } else {
        lcd.print("--.-C");
    }

    lcd.setCursor(0, 1);
    lcd.write(5);
    if (d.valid && d.humiMin < 900) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%5.1f%%", d.humiMin);
        lcd.print(buf);
    } else {
        lcd.print("--.-%");
    }
    lcd.print("  ");
    lcd.write(4);
    if (d.valid && d.humiMax > -900) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%5.1f%%", d.humiMax);
        lcd.print(buf);
    } else {
        lcd.print("--.-%");
    }
}

// ── Tela 4: Status APRS ────────────────────────────────────
static void drawScreen4() {
    lcd.setCursor(0, 0);
    lcd.write(7); // antena
    lcd.print(" APRS ");
    lcd.print(aprsGetStatus().substring(0, 9));
    lcd.print("     ");

    lcd.setCursor(0, 1);
    lcd.print("TX:");
    lcd.print(aprsGetSendCount());
    lcd.print(" ");

    unsigned long last = aprsGetLastSendTime();
    if (last > 0) {
        unsigned long ago = (millis() - last) / 1000;
        if (ago < 60) {
            lcd.print(ago);
            lcd.print("s atras    ");
        } else {
            lcd.print(ago / 60);
            lcd.print("m atras    ");
        }
    } else {
        lcd.print("Nunca      ");
    }
}

// ── Tela 5: Info da Rede ────────────────────────────────────
static void drawScreen5() {
    lcd.setCursor(0, 0);
    lcd.write(3); // wifi
    if (WiFi.status() == WL_CONNECTED) {
        lcd.print(" ");
        String ip = WiFi.localIP().toString();
        char buf[16];
        snprintf(buf, sizeof(buf), "%-15s", ip.c_str());
        lcd.print(buf);
    } else {
        lcd.print(" Desconectado   ");
    }
    lcd.setCursor(0, 1);
    if (WiFi.status() == WL_CONNECTED) {
        lcd.print("RSSI:");
        lcd.print(WiFi.RSSI());
        lcd.print("dBm      ");
    } else {
        lcd.print("Sem WiFi...     ");
    }
}

// ── Tela 6: Vento (OpenWeather) ─────────────────────────────
static void drawScreen6() {
    WeatherData &w = getWeatherData();
    lcd.setCursor(0, 0);
    if (w.valid) {
        char buf[17];
        String dir = weatherWindDirection(w.windDeg);
        snprintf(buf, sizeof(buf), "Vento:%3s %4.1fms", dir.c_str(), w.windSpeed);
        lcd.print(buf);
    } else {
        lcd.print("Vento: --- --m/s");
    }
    lcd.setCursor(0, 1);
    if (w.valid && w.windGust > 0) {
        char buf[17];
        snprintf(buf, sizeof(buf), "Rajada:   %4.1fms", w.windGust);
        lcd.print(buf);
    } else {
        lcd.print("Rajada: ---     ");
    }
}

// ── Tela 7: Pressão + Visibilidade ─────────────────────────
static void drawScreen7() {
    WeatherData &w = getWeatherData();
    lcd.setCursor(0, 0);
    if (w.valid && w.pressure > 0) {
        char buf[17];
        snprintf(buf, sizeof(buf), "Pressao:%4.0fhPa", w.pressure);
        lcd.print(buf);
    } else {
        lcd.print("Pressao: --- hPa");
    }
    lcd.setCursor(0, 1);
    if (w.valid) {
        char buf[17];
        if (w.visibility >= 1000) {
            snprintf(buf, sizeof(buf), "Visib: %4.1f km  ", w.visibility / 1000.0f);
        } else {
            snprintf(buf, sizeof(buf), "Visib: %4d m   ", w.visibility);
        }
        lcd.print(buf);
    } else {
        lcd.print("Visib: --- m    ");
    }
}

// ── Tela 8: Tempo + Nuvens ──────────────────────────────────
static void drawScreen8() {
    WeatherData &w = getWeatherData();
    lcd.setCursor(0, 0);
    if (w.valid) {
        String desc = weatherDescriptionPT(w.weatherId);
        char buf[17];
        snprintf(buf, sizeof(buf), "%-16s", desc.c_str());
        lcd.print(buf);
    } else {
        lcd.print("Tempo: ---      ");
    }
    lcd.setCursor(0, 1);
    if (w.valid) {
        char buf[17];
        if (w.rain1h > 0) {
            snprintf(buf, sizeof(buf), "Nuv:%3d%% Ch%.1fmm", w.clouds, w.rain1h);
        } else {
            snprintf(buf, sizeof(buf), "Nuvens:    %3d%% ", w.clouds);
        }
        lcd.print(buf);
    } else {
        lcd.print("Nuvens: ---     ");
    }
}

// ── Tela 9: Nascer/Pôr do Sol ──────────────────────────────
static void drawScreen9() {
    WeatherData &w = getWeatherData();
    lcd.setCursor(0, 0);
    lcd.write(2); // sol
    if (w.valid && w.sunrise > 0) {
        time_t sr = w.sunrise;
        struct tm *tsr = localtime(&sr);
        char buf[17];
        snprintf(buf, sizeof(buf), "Nasce:    %02d:%02d ", tsr->tm_hour, tsr->tm_min);
        lcd.print(buf);
    } else {
        lcd.print(" Nasce: --:--   ");
    }
    lcd.setCursor(0, 1);
    lcd.print(" ");
    if (w.valid && w.sunset > 0) {
        time_t ss = w.sunset;
        struct tm *tss = localtime(&ss);
        char buf[17];
        snprintf(buf, sizeof(buf), "Poe-se:   %02d:%02d ", tss->tm_hour, tss->tm_min);
        lcd.print(buf);
    } else {
        lcd.print("Poe-se: --:--  ");
    }
}

// ── Tela 10: Alertas Meteorológicos ─────────────────────────
static void drawScreen10() {
    AlertData &a = getAlertData();
    lcd.setCursor(0, 0);
    if (!a.valid) {
        lcd.print("! Alertas: ---  ");
        lcd.setCursor(0, 1);
        lcd.print("Sem dados...    ");
    } else if (a.count == 0) {
        lcd.write(6); // coração
        lcd.print(" Sem Alertas   ");
        lcd.setCursor(0, 1);
        lcd.print("Tudo tranquilo! ");
    } else {
        // Mostra o primeiro alerta (roda entre eles via scroll)
        static int alertIdx = 0;
        static unsigned long lastAlertScroll = 0;
        if (millis() - lastAlertScroll > 4000) {
            alertIdx = (alertIdx + 1) % a.count;
            lastAlertScroll = millis();
        }
        if (alertIdx >= a.count) alertIdx = 0;

        // Linha 1: ícone + severidade INMET
        lcd.print("! ");
        String sev = a.alerts[alertIdx].severidade;
        if (sev.length() > 14) sev = sev.substring(0, 14);
        char buf1[17];
        snprintf(buf1, sizeof(buf1), "%-14s", sev.c_str());
        lcd.print(buf1);

        // Linha 2: descrição do alerta
        lcd.setCursor(0, 1);
        String desc = a.alerts[alertIdx].descricao;
        if (desc.length() > 16) desc = desc.substring(0, 16);
        char buf2[17];
        snprintf(buf2, sizeof(buf2), "%-16s", desc.c_str());
        lcd.print(buf2);
    }
}

// ── Tela 11: Comparação DHT vs OWM ─────────────────────────
static void drawScreen11() {
    SensorData &d = getSensorData();
    WeatherData &w = getWeatherData();
    lcd.setCursor(0, 0);
    if (d.valid && w.valid) {
        char buf[20];
        snprintf(buf, sizeof(buf), "DHT:%5.1f OWM:%4.1f", d.temperature, w.owmTemp);
        buf[16] = '\0';
        lcd.print(buf);
    } else {
        lcd.print("DHT:--.- OWM:--.");
    }
    lcd.setCursor(0, 1);
    if (d.valid && w.valid) {
        float diff = d.temperature - w.owmTemp;
        char buf[20];
        snprintf(buf, sizeof(buf), "Diff:%+5.1f%cC    ", diff, 223);
        buf[16] = '\0';
        lcd.print(buf);
    } else {
        lcd.print("Diff: --.- C    ");
    }
}

// ── Tela 12: QRA Locator (Maidenhead) ──────────────────────
static void drawScreen12() {
    lcd.setCursor(0, 0);
    lcd.write(7); // antena
    lcd.print(" QRA Locator:  ");
    lcd.setCursor(0, 1);
    String grid = "------";
    if (pDispCfg && (pDispCfg->aprsLat != 0.0f || pDispCfg->aprsLon != 0.0f)) {
        grid = calcMaidenhead(pDispCfg->aprsLat, pDispCfg->aprsLon);
    }
    char buf[17];
    snprintf(buf, sizeof(buf), "  Grid: %-8s", grid.c_str());
    lcd.print(buf);
}

// ── Tela 13: Tendência Barométrica ──────────────────────────
static void drawScreen13() {
    WeatherData &w = getWeatherData();
    lcd.setCursor(0, 0);
    if (w.valid && w.pressure > 0) {
        int trend = getPressureTrend();
        char arrow;
        if (trend > 0) arrow = 0x04;      // charUp custom
        else if (trend < 0) arrow = 0x05;  // charDown custom
        else arrow = '=';
        char buf[17];
        snprintf(buf, sizeof(buf), "Bar:%4.0fhPa  ", w.pressure);
        lcd.print(buf);
        lcd.write(arrow);
        lcd.print(" ");
    } else {
        lcd.print("Bar: --- hPa    ");
    }
    lcd.setCursor(0, 1);
    float delta = getPressureTrendDelta();
    if (w.valid && w.pressure > 0) {
        char buf[17];
        snprintf(buf, sizeof(buf), "Tend:%+5.1f hPa  ", delta);
        lcd.print(buf);
    } else {
        lcd.print("Tend: --.- hPa  ");
    }
}

// ── Atualização do display ──────────────────────────────────
void displayUpdate() {
    // Se está mostrando mensagem temporária, espera acabar
    if (messageShowing) {
        if (millis() > messageEndTime) {
            messageShowing = false;
        } else {
            return;
        }
    }

    // Auto-rotação
    if (millis() - lastRotateTime >= rotateIntervalMs) {
        lastRotateTime = millis();
        currentScreen = (currentScreen + 1) % LCD_NUM_SCREENS;
    }

    switch (currentScreen) {
        case 0: drawScreen0(); break;
        case 1: drawScreen1(); break;
        case 2: drawScreen2(); break;
        case 3: drawScreen3(); break;
        case 4: drawScreen4(); break;
        case 5: drawScreen5(); break;
        case 6: drawScreen6(); break;
        case 7: drawScreen7(); break;
        case 8: drawScreen8(); break;
        case 9: drawScreen9(); break;
        case 10: drawScreen10(); break;
        case 11: drawScreen11(); break;
        case 12: drawScreen12(); break;
        case 13: drawScreen13(); break;
        default: drawScreen0(); break;
    }
}

void displayNextScreen() {
    currentScreen = (currentScreen + 1) % LCD_NUM_SCREENS;
    lastRotateTime = millis(); // Reset timer de auto-rotação
    // Redesenha imediatamente
    messageShowing = false;
    switch (currentScreen) {
        case 0: drawScreen0(); break;
        case 1: drawScreen1(); break;
        case 2: drawScreen2(); break;
        case 3: drawScreen3(); break;
        case 4: drawScreen4(); break;
        case 5: drawScreen5(); break;
        case 6: drawScreen6(); break;
        case 7: drawScreen7(); break;
        case 8: drawScreen8(); break;
        case 9: drawScreen9(); break;
        case 10: drawScreen10(); break;
        case 11: drawScreen11(); break;
        case 12: drawScreen12(); break;
        case 13: drawScreen13(); break;
    }
    Serial.printf("[LCD] Tela: %d/%d\n", currentScreen + 1, LCD_NUM_SCREENS);
}

void displaySetBacklight(bool on) {
    if (on) lcd.backlight();
    else lcd.noBacklight();
}

void displayShowMessage(const char* line1, const char* line2, int durationMs) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(line1);
    lcd.setCursor(0, 1);
    lcd.print(line2);
    messageShowing = true;
    messageEndTime = millis() + durationMs;
}

int displayGetCurrentScreen() {
    return currentScreen;
}
