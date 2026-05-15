// ============================================================
// SimpleAPRS - sensors.cpp
// Leitura DHT21 + cálculos meteorológicos avançados
// ============================================================
#include "sensors.h"
#include <DHT.h>

#include <math.h>

// Anemômetro
volatile unsigned long anemoRevolutions = 0;
volatile unsigned long anemoLastTick = 0;
static unsigned long anemoSampleStart = 0;
static float anemoWindSpeed = 0;
const float ANEMO_FACTOR = 0.18f; // 1 volta = 0.18 m/s (ajuste conforme calibragem)
const unsigned long ANEMO_SAMPLE_MS = 5000; // janela de amostragem (5s para resposta rápida)

static DHT dht(PIN_DHT, DHT_TYPE);
static SensorData sData;
static unsigned long lastReadTime = 0;

// ── Cálculo do Ponto de Orvalho (Magnus-Tetens) ────────────
static float calcDewPoint(float tempC, float humidity) {
    const float a = 17.271f;
    const float b = 237.7f;
    float gamma = (a * tempC / (b + tempC)) + log(humidity / 100.0f);
    return (b * gamma) / (a - gamma);
}

// ── Umidade Absoluta (g/m³) ─────────────────────────────────
static float calcAbsoluteHumidity(float tempC, float relHumidity) {
    // Fórmula de approximação usando a equação de Antoine
    float absTemp = tempC + 273.15f;
    float satVaporPressure = 6.112f * exp((17.67f * tempC) / (tempC + 243.5f));
    float vaporPressure = (relHumidity / 100.0f) * satVaporPressure;
    return (2.1674f * vaporPressure) / absTemp; // g/m³
}

// ── Nível de Conforto Térmico ───────────────────────────────
static String calcComfortLevel(float tempC, float humidity) {
    float hi = dht.computeHeatIndex(tempC, humidity, false);

    if (tempC < 5.0f)   return "Muito Frio!";
    if (tempC < 10.0f)  return "Frio";
    if (tempC < 18.0f)  return "Fresco";

    if (hi < 27.0f && humidity >= 30.0f && humidity <= 60.0f)
        return "Confortavel";
    if (hi < 27.0f)
        return "Agradavel";
    if (hi < 32.0f)
        return "Atencao: Calor";
    if (hi < 41.0f)
        return "Perigo: Quente";
    if (hi < 54.0f)
        return "Perigo Extremo!";

    return "Risco de Vida!";
}

// ── Inicialização ───────────────────────────────────────────
void sensorsInit() {
    dht.begin();

    sData.temperature    = 0;
    sData.humidity       = 0;
    sData.heatIndex      = 0;
    sData.dewPoint       = 0;
    sData.tempFahrenheit = 0;
    sData.absHumidity    = 0;
    sData.comfortLevel   = "Aguardando...";
    sData.valid          = false;
    sData.timestamp      = 0;
    sData.tempMin        = 999.0f;
    sData.tempMax        = -999.0f;
    sData.humiMin        = 999.0f;
    sData.humiMax        = -999.0f;
    sData.tempMinTime    = 0;
    sData.tempMaxTime    = 0;
    sData.humiMinTime    = 0;
    sData.humiMaxTime    = 0;
    sData.windSpeed      = 0;
    sData.windLastSample = 0;

    pinMode(PIN_ANEMO, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_ANEMO), anemoISR, RISING);
    anemoSampleStart = millis();

    Serial.println(F("[SENSOR] DHT21 (AM2301) inicializado no GPIO14"));
    Serial.println(F("[SENSOR] Anemômetro inicializado no GPIO12"));
}

// ── Leitura e processamento ─────────────────────────────────
void sensorsRead() {
    if (millis() - lastReadTime < SENSOR_READ_INTERVAL && lastReadTime != 0) {
        return;
    }
    lastReadTime = millis();

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (isnan(h) || isnan(t)) {
        sData.valid = false;
        Serial.println(F("[SENSOR] ERRO: Falha na leitura do DHT21!"));
        return;
    }

    sData.temperature    = t;
    sData.humidity       = h;
    sData.tempFahrenheit = t * 9.0f / 5.0f + 32.0f;
    sData.heatIndex      = dht.computeHeatIndex(t, h, false);
    sData.dewPoint       = calcDewPoint(t, h);
    sData.absHumidity    = calcAbsoluteHumidity(t, h);
    sData.comfortLevel   = calcComfortLevel(t, h);
    sData.valid          = true;
    sData.timestamp      = millis();

    // Anemômetro: cálculo preciso por janela móvel
    unsigned long now = millis();
    if (now - anemoSampleStart >= ANEMO_SAMPLE_MS) {
        noInterrupts();
        unsigned long revs = anemoRevolutions;
        anemoRevolutions = 0;
        interrupts();
        float seconds = (now - anemoSampleStart) / 1000.0f;
        anemoWindSpeed = (revs * ANEMO_FACTOR) / seconds;
        anemoSampleStart = now;
        sData.windSpeed = anemoWindSpeed;
        sData.windLastSample = now;
    }

    // Atualiza min/max
    if (t < sData.tempMin) { sData.tempMin = t; sData.tempMinTime = millis(); }
    if (t > sData.tempMax) { sData.tempMax = t; sData.tempMaxTime = millis(); }
    if (h < sData.humiMin) { sData.humiMin = h; sData.humiMinTime = millis(); }
    if (h > sData.humiMax) { sData.humiMax = h; sData.humiMaxTime = millis(); }

    // Debug serial
    Serial.println(F("────────────────────────────────────────"));
    Serial.printf("[SENSOR] Temp: %.1f°C (%.1f°F) | Umid: %.1f%%\n", t, sData.tempFahrenheit, h);
    Serial.printf("[SENSOR] Heat Index: %.1f°C | Dew Point: %.1f°C\n", sData.heatIndex, sData.dewPoint);
    Serial.printf("[SENSOR] Umid.Abs: %.2f g/m3 | Conforto: %s\n", sData.absHumidity, sData.comfortLevel.c_str());
    Serial.printf("[SENSOR] Min/Max T: %.1f/%.1f°C | Min/Max H: %.1f/%.1f%%\n",
                  sData.tempMin, sData.tempMax, sData.humiMin, sData.humiMax);
    Serial.printf("[SENSOR] Vento local: %.2f m/s\n", sData.windSpeed);
// ── Anemômetro: rotina de interrupção ─────────────────────
// Protótipo da ISR do anemômetro
void anemoISR();
void anemoISR() {
    anemoRevolutions++;
    anemoLastTick = micros();
}

float getWindSpeed() {
    return anemoWindSpeed;
}
void anemoISR() {
    anemoRevolutions++;
    anemoLastTick = micros();
}

float getWindSpeed() {
    return anemoWindSpeed;
}
}

SensorData& getSensorData() {
    return sData;
}

void sensorsResetMinMax() {
    sData.tempMin  = sData.temperature;
    sData.tempMax  = sData.temperature;
    sData.humiMin  = sData.humidity;
    sData.humiMax  = sData.humidity;
    sData.tempMinTime = millis();
    sData.tempMaxTime = millis();
    sData.humiMinTime = millis();
    sData.humiMaxTime = millis();
    Serial.println(F("[SENSOR] Min/Max resetados"));
}

String getComfortEmoji() {
    if (!sData.valid) return "?";
    float t = sData.temperature;
    if (t < 5)  return "*"; // muito frio
    if (t < 18) return "~"; // fresco
    if (t < 27) return "+"; // agradável
    if (t < 35) return "!"; // quente
    return "!!";            // muito quente
}
