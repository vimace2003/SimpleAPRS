// ============================================================
// SimpleAPRS - aprs.cpp
// Conexão APRS-IS via TCP + formatação de pacotes WX
// ============================================================
#include "aprs.h"
#include "weather.h"
#include <ESP8266WiFi.h>
#include <time.h>

static WiFiClient aprsClient;
static String lastPacket = "";
static unsigned long lastSendTime = 0;
static int sendCount = 0;
static String statusStr = "Idle";

// ── Gera o passcode APRS (hash do callsign) ────────────────
static int calcPasscode(const char* callsign) {
    // Algoritmo padrão de passcode APRS-IS
    char rootCall[10];
    strncpy(rootCall, callsign, sizeof(rootCall));
    // Remove SSID se presente
    char* dash = strchr(rootCall, '-');
    if (dash) *dash = '\0';
    // Converte para maiúsculas
    for (int i = 0; rootCall[i]; i++) {
        rootCall[i] = toupper(rootCall[i]);
    }

    int hash = 0x73e2;
    int len = strlen(rootCall);
    for (int i = 0; i < len; i += 2) {
        hash ^= rootCall[i] << 8;
        if (i + 1 < len) {
            hash ^= rootCall[i + 1];
        }
    }
    return hash & 0x7FFF;
}

// ── Formata coordenada APRS (lat) ──────────────────────────
static String formatAPRSLat(float lat) {
    char ns = (lat >= 0) ? 'N' : 'S';
    lat = fabs(lat);
    int deg = (int)lat;
    float min = (lat - deg) * 60.0f;
    char buf[20];
    snprintf(buf, sizeof(buf), "%02d%05.2f%c", deg, min, ns);
    return String(buf);
}

// ── Formata coordenada APRS (lon) ──────────────────────────
static String formatAPRSLon(float lon) {
    char ew = (lon >= 0) ? 'E' : 'W';
    lon = fabs(lon);
    int deg = (int)lon;
    float min = (lon - deg) * 60.0f;
    char buf[20];
    snprintf(buf, sizeof(buf), "%03d%05.2f%c", deg, min, ew);
    return String(buf);
}

// ── Formata timestamp APRS (DHM zulu) ──────────────────────
static String formatAPRSTimestamp() {
    time_t now = time(nullptr);
    struct tm *t = gmtime(&now);
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d%02d%02dz", t->tm_mday, t->tm_hour, t->tm_min);
    return String(buf);
}

void aprsInit(AppConfig &cfg) {
    // Calcula e mostra o passcode
    int passcode = calcPasscode(cfg.aprsCallsign);
    Serial.printf("[APRS] Callsign: %s-%d\n", cfg.aprsCallsign, cfg.aprsSsid);
    Serial.printf("[APRS] Passcode calculado: %d\n", passcode);
    Serial.printf("[APRS] Servidor: %s:%d\n", cfg.aprsServer, cfg.aprsPort);
    Serial.printf("[APRS] Posição: %.4f, %.4f\n", cfg.aprsLat, cfg.aprsLon);

    // Atualiza o passcode na config
    snprintf(cfg.aprsPasscode, sizeof(cfg.aprsPasscode), "%d", passcode);

    statusStr = "Pronto";
}

// ── Conexão ao servidor APRS-IS ─────────────────────────────
static bool aprsConnect(AppConfig &cfg) {
    if (aprsClient.connected()) return true;

    Serial.printf("[APRS] Conectando a %s:%d...\n", cfg.aprsServer, cfg.aprsPort);
    statusStr = "Conectando...";

    if (!aprsClient.connect(cfg.aprsServer, cfg.aprsPort)) {
        Serial.println(F("[APRS] ERRO: Falha na conexão TCP!"));
        statusStr = "Erro TCP";
        return false;
    }

    // Espera banner do servidor
    unsigned long timeout = millis() + 5000;
    while (!aprsClient.available() && millis() < timeout) {
        delay(50);
    }
    if (aprsClient.available()) {
        String banner = aprsClient.readStringUntil('\n');
        Serial.printf("[APRS] Banner: %s\n", banner.c_str());
    }

    // Envia login
    char loginStr[128];
    snprintf(loginStr, sizeof(loginStr),
             "user %s-%d pass %s vers SimpleAPRS %s filter r/%.0f/%.0f/1\r\n",
             cfg.aprsCallsign, cfg.aprsSsid, cfg.aprsPasscode,
             VERSION, cfg.aprsLat, cfg.aprsLon);

    aprsClient.print(loginStr);
    Serial.printf("[APRS] Login: %s", loginStr);

    // Espera resposta de login
    timeout = millis() + 5000;
    while (!aprsClient.available() && millis() < timeout) {
        delay(50);
    }
    if (aprsClient.available()) {
        String response = aprsClient.readStringUntil('\n');
        Serial.printf("[APRS] Resposta: %s\n", response.c_str());
        if (response.indexOf("verified") > 0 || response.indexOf("logresp") >= 0) {
            statusStr = "Conectado";
            Serial.println(F("[APRS] Login aceito!"));
            return true;
        }
    }

    statusStr = "Login falhou";
    Serial.println(F("[APRS] ERRO: Login não confirmado"));
    return false;
}

// ── Envia pacote de clima WX ────────────────────────────────
bool aprsSendWeather(AppConfig &cfg, SensorData &data, WeatherData &wx) {
    if (!cfg.aprsEnabled) {
        statusStr = "Desabilitado";
        return false;
    }

    if (!data.valid) {
        Serial.println(F("[APRS] Dados do sensor inválidos, não enviando"));
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        statusStr = "Sem WiFi";
        return false;
    }

    if (!aprsConnect(cfg)) {
        return false;
    }

    // Formata pacote APRS Weather completo
    // Formato: cSSSsSSSgGGGtTTTrRRRpPPPPPPhHHbBBBBB
    // c=wind dir(°), s=wind speed(mph), g=gust(mph), t=temp(°F)
    // r=rain last 1h(1/100 inch), p=rain 24h, P=rain midnight
    // h=humidity(%), b=pressure(1/10 hPa)

    String ts = formatAPRSTimestamp();
    String lat = formatAPRSLat(cfg.aprsLat);
    String lon = formatAPRSLon(cfg.aprsLon);

    // Temperatura do DHT21 em Fahrenheit
    int tempF = (int)round(data.tempFahrenheit);
    // Umidade do DHT21: 00 = 100%
    int hum = (int)round(data.humidity);
    if (hum >= 100) hum = 0;

    // Monta campos de vento (prioriza local, fallback OWM)
    char windDir[4], windSpd[4], windGst[4];
    int windDeg = wx.valid && wx.windDeg >= 0 ? wx.windDeg : -1;
    float windSpeedLocal = (data.windSpeed > 0.01f) ? data.windSpeed : -1;
    float windSpeed = windSpeedLocal > 0 ? windSpeedLocal : (wx.valid ? wx.windSpeed : -1);
    float windGust = wx.valid ? wx.windGust : -1;
    if (windDeg >= 0) {
        snprintf(windDir, sizeof(windDir), "%03d", windDeg);
    } else {
        strncpy(windDir, "...", sizeof(windDir));
    }
    if (windSpeed >= 0) {
        int mph = (int)round(windSpeed * 2.23694f);
        snprintf(windSpd, sizeof(windSpd), "%03d", mph);
    } else {
        strncpy(windSpd, "...", sizeof(windSpd));
    }
    if (windGust > 0) {
        int gmph = (int)round(windGust * 2.23694f);
        snprintf(windGst, sizeof(windGst), "%03d", gmph);
    } else {
        strncpy(windGst, "...", sizeof(windGst));
    }

    // Chuva (mm → 1/100 inch: 1mm = 3.937 hundredths of inch)
    char rainStr[4];
    if (wx.valid && wx.rain1h > 0) {
        int r100 = (int)round(wx.rain1h * 3.937f);
        if (r100 > 999) r100 = 999;
        snprintf(rainStr, sizeof(rainStr), "%03d", r100);
    } else {
        strncpy(rainStr, "000", sizeof(rainStr));
    }

    // Pressão (hPa → 1/10 hPa, 5 dígitos)
    char pressStr[6];
    if (wx.valid && wx.pressure > 0) {
        int p10 = (int)round(wx.pressure * 10.0f);
        snprintf(pressStr, sizeof(pressStr), "%05d", p10);
    } else {
        strncpy(pressStr, ".....", sizeof(pressStr));
    }

    // Determina o comentário: usa alerta INMET se ativo, senão o padrão
    String activeComment = getActiveAlertComment();
    String commentStr = (activeComment.length() > 0) ? activeComment : String(cfg.aprsComment);
    // Sanitiza caracteres especiais APRS: '|' e '~' são delimitadores de telemetria
    commentStr.replace("|", "-");
    commentStr.replace("~", "-");
    const char* comment = commentStr.c_str();

    // Altitude em pés (converter metros → pés)
    int altFeet = (int)round(cfg.aprsAltitude * 3.28084f);

    // Debug altitude
    Serial.printf("[APRS] Altitude: %d m = %d ft\n", cfg.aprsAltitude, altFeet);

    char wxPacket[APRS_MAX_PACKET_LEN];
    snprintf(wxPacket, sizeof(wxPacket),
             "%s-%d>APWX01,TCPIP*:@%s%s/%s_c%ss%sg%st%03dr%sp000P000h%02db%s/A=%06d %s\r\n",
             cfg.aprsCallsign, cfg.aprsSsid,
             ts.c_str(), lat.c_str(), lon.c_str(),
             windDir, windSpd, windGst,
             tempF, rainStr,
             hum, pressStr, altFeet,
             comment);

    // Envia
    aprsClient.print(wxPacket);
    lastPacket = String(wxPacket);
    lastPacket.trim();
    lastSendTime = millis();
    sendCount++;

    Serial.println(F("════════════════════════════════════════"));
    Serial.printf("[APRS] TX #%d: %s\n", sendCount, lastPacket.c_str());
    Serial.println(F("════════════════════════════════════════"));

    statusStr = "TX OK";
    return true;
}

// ── Envia beacons extras de posição ──────────────────────────
bool aprsSendExtraBeacons(AppConfig &cfg) {
    if (!cfg.aprsEnabled) return false;
    if (WiFi.status() != WL_CONNECTED) return false;
    if (cfg.beaconCount == 0) return false;
    if (!aprsConnect(cfg)) return false;

    int sent = 0;
    for (int i = 0; i < cfg.beaconCount && i < MAX_EXTRA_BEACONS; i++) {
        BeaconExtra &b = cfg.beacons[i];
        if (!b.enabled || strlen(b.callsign) == 0) continue;

        String lat = formatAPRSLat(b.lat);
        String lon = formatAPRSLon(b.lon);
        int altFeet = (int)round(b.altitude * 3.28084f);

        // Monta callsign com ou sem SSID
        char callsignFull[16];
        if (b.ssid >= 0 && b.ssid <= 15) {
            snprintf(callsignFull, sizeof(callsignFull), "%s-%d", b.callsign, b.ssid);
        } else {
            snprintf(callsignFull, sizeof(callsignFull), "%s", b.callsign);
        }

        // Pacote: CALL>APWX01,TCPIP*:!lat<symTable>lon<symChar>/A=altFt comment
        char packet[APRS_MAX_PACKET_LEN];
        snprintf(packet, sizeof(packet),
                 "%s>APWX01,TCPIP*:!%s%c%s%c/A=%06d %s\r\n",
                 callsignFull,
                 lat.c_str(), b.symbolTable, lon.c_str(), b.symbolChar,
                 altFeet, b.comment);

        aprsClient.print(packet);
        sent++;

        Serial.println(F("════════════════════════════════════════"));
        Serial.printf("[APRS] Beacon #%d TX: %s", i + 1, packet);
        Serial.println(F("════════════════════════════════════════"));

        if (i < cfg.beaconCount - 1) delay(300); // Intervalo entre beacons
        yield();
    }

    if (sent > 0) {
        Serial.printf("[APRS] %d beacon(s) extra(s) enviado(s)\n", sent);
    }
    return sent > 0;
}

bool aprsIsConnected() {
    return aprsClient.connected();
}

String aprsGetLastPacket() {
    return lastPacket;
}

unsigned long aprsGetLastSendTime() {
    return lastSendTime;
}

int aprsGetSendCount() {
    return sendCount;
}

String aprsGetStatus() {
    return statusStr;
}
