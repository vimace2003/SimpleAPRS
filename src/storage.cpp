// ============================================================
// SimpleAPRS - storage.cpp
// Persistência de configurações no LittleFS
// ============================================================
#include "storage.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

#define CONFIG_FILE "/config.json"

bool storageInit() {
    if (!LittleFS.begin()) {
        Serial.println(F("[STORAGE] ERRO: Falha ao montar LittleFS!"));
        Serial.println(F("[STORAGE] Tentando formatar..."));
        if (LittleFS.format()) {
            Serial.println(F("[STORAGE] LittleFS formatado com sucesso"));
            LittleFS.begin();
        } else {
            Serial.println(F("[STORAGE] ERRO: Falha ao formatar!"));
            return false;
        }
    }
    Serial.println(F("[STORAGE] LittleFS montado"));
    return true;
}

bool storageSave(const AppConfig &cfg) {
    JsonDocument doc;

    doc["wifiSSID"]          = cfg.wifiSSID;
    doc["wifiPassword"]      = cfg.wifiPassword;
    doc["wifi2SSID"]         = cfg.wifi2SSID;
    doc["wifi2Password"]     = cfg.wifi2Password;
    doc["aprsCallsign"]      = cfg.aprsCallsign;
    doc["aprsSsid"]          = cfg.aprsSsid;
    doc["aprsPasscode"]      = cfg.aprsPasscode;
    doc["aprsServer"]        = cfg.aprsServer;
    doc["aprsPort"]          = cfg.aprsPort;
    doc["aprsComment"]       = cfg.aprsComment;
    doc["aprsLat"]           = cfg.aprsLat;
    doc["aprsLon"]           = cfg.aprsLon;
    doc["aprsAltitude"]      = cfg.aprsAltitude;
    doc["aprsSendInterval"]  = cfg.aprsSendInterval;
    doc["aprsEnabled"]       = cfg.aprsEnabled;
    doc["tempAlertHigh"]     = cfg.tempAlertHigh;
    doc["tempAlertLow"]      = cfg.tempAlertLow;
    doc["humiAlertHigh"]     = cfg.humiAlertHigh;
    doc["humiAlertLow"]      = cfg.humiAlertLow;
    doc["buzzerEnabled"]     = cfg.buzzerEnabled;
    doc["lcdRotateInterval"] = cfg.lcdRotateInterval;
    doc["lcdBacklight"]      = cfg.lcdBacklight;
    doc["utcOffset"]         = cfg.utcOffset;
    doc["owmApiKey"]         = cfg.owmApiKey;
    doc["owmEnabled"]        = cfg.owmEnabled;
    doc["owmInterval"]       = cfg.owmInterval;
    doc["alertsEnabled"]     = cfg.alertsEnabled;
    doc["alertsInterval"]    = cfg.alertsInterval;
    doc["alertsRegion"]      = cfg.alertsRegion;
    doc["stationName"]       = cfg.stationName;

    // Beacons extras
    doc["beaconCount"]       = cfg.beaconCount;
    JsonArray beaconsArr = doc["beacons"].to<JsonArray>();
    for (int i = 0; i < cfg.beaconCount && i < MAX_EXTRA_BEACONS; i++) {
        JsonObject b = beaconsArr.add<JsonObject>();
        b["enabled"]     = cfg.beacons[i].enabled;
        b["callsign"]    = cfg.beacons[i].callsign;
        b["ssid"]        = cfg.beacons[i].ssid;
        b["lat"]         = cfg.beacons[i].lat;
        b["lon"]         = cfg.beacons[i].lon;
        b["altitude"]    = cfg.beacons[i].altitude;
        b["symbolTable"] = String(cfg.beacons[i].symbolTable);
        b["symbolChar"]  = String(cfg.beacons[i].symbolChar);
        b["comment"]     = cfg.beacons[i].comment;
    }

    File file = LittleFS.open(CONFIG_FILE, "w");
    if (!file) {
        Serial.println(F("[STORAGE] ERRO: Não conseguiu abrir arquivo para escrita!"));
        return false;
    }

    serializeJson(doc, file);
    file.close();

    Serial.println(F("[STORAGE] Configurações salvas com sucesso"));
    return true;
}

bool storageLoad(AppConfig &cfg) {
    if (!LittleFS.exists(CONFIG_FILE)) {
        Serial.println(F("[STORAGE] Arquivo de config não encontrado, usando padrões"));
        setDefaultConfig(cfg);
        return false;
    }

    File file = LittleFS.open(CONFIG_FILE, "r");
    if (!file) {
        Serial.println(F("[STORAGE] ERRO: Não conseguiu abrir arquivo para leitura!"));
        setDefaultConfig(cfg);
        return false;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        Serial.printf("[STORAGE] ERRO ao ler JSON: %s\n", error.c_str());
        setDefaultConfig(cfg);
        return false;
    }

    // Carrega com fallback para padrão (genéricos, sem dados sensíveis)
    strlcpy(cfg.wifiSSID,     doc["wifiSSID"]     | "",                     sizeof(cfg.wifiSSID));
    strlcpy(cfg.wifiPassword, doc["wifiPassword"] | "",                     sizeof(cfg.wifiPassword));
    strlcpy(cfg.wifi2SSID,    doc["wifi2SSID"]    | "",                     sizeof(cfg.wifi2SSID));
    strlcpy(cfg.wifi2Password,doc["wifi2Password"]| "",                     sizeof(cfg.wifi2Password));
    strlcpy(cfg.aprsCallsign, doc["aprsCallsign"] | "N0CALL",              sizeof(cfg.aprsCallsign));
    cfg.aprsSsid =            doc["aprsSsid"]      | 13;
    strlcpy(cfg.aprsPasscode, doc["aprsPasscode"] | "0",                    sizeof(cfg.aprsPasscode));
    strlcpy(cfg.aprsServer,   doc["aprsServer"]   | APRS_SERVER_DEFAULT,    sizeof(cfg.aprsServer));
    cfg.aprsPort =            doc["aprsPort"]      | APRS_PORT_DEFAULT;
    strlcpy(cfg.aprsComment,  doc["aprsComment"]  | "SimpleAPRS WX Station",sizeof(cfg.aprsComment));
    cfg.aprsLat =             doc["aprsLat"]       | 0.0f;
    cfg.aprsLon =             doc["aprsLon"]       | 0.0f;
    cfg.aprsAltitude =        doc["aprsAltitude"]  | 0;
    cfg.aprsSendInterval =    doc["aprsSendInterval"] | 600;
    cfg.aprsEnabled =         doc["aprsEnabled"]   | false;
    cfg.tempAlertHigh =       doc["tempAlertHigh"] | TEMP_ALERT_HIGH_DEFAULT;
    cfg.tempAlertLow =        doc["tempAlertLow"]  | TEMP_ALERT_LOW_DEFAULT;
    cfg.humiAlertHigh =       doc["humiAlertHigh"] | HUMI_ALERT_HIGH_DEFAULT;
    cfg.humiAlertLow =        doc["humiAlertLow"]  | HUMI_ALERT_LOW_DEFAULT;
    cfg.buzzerEnabled =       doc["buzzerEnabled"] | true;
    cfg.lcdRotateInterval =   doc["lcdRotateInterval"] | 5;
    cfg.lcdBacklight =        doc["lcdBacklight"]  | true;
    cfg.utcOffset =           doc["utcOffset"]     | UTC_OFFSET;
    strlcpy(cfg.owmApiKey,    doc["owmApiKey"]    | "",                     sizeof(cfg.owmApiKey));
    cfg.owmEnabled =          doc["owmEnabled"]    | false;
    cfg.owmInterval =         doc["owmInterval"]   | 300;
    cfg.alertsEnabled =       doc["alertsEnabled"] | true;
    cfg.alertsInterval =      doc["alertsInterval"]| 600;
    strlcpy(cfg.alertsRegion, doc["alertsRegion"] | "",                     sizeof(cfg.alertsRegion));
    strlcpy(cfg.stationName,  doc["stationName"]  | "SimpleAPRS WX",        sizeof(cfg.stationName));

    // Beacons extras
    cfg.beaconCount = doc["beaconCount"] | 0;
    if (cfg.beaconCount > MAX_EXTRA_BEACONS) cfg.beaconCount = MAX_EXTRA_BEACONS;
    memset(cfg.beacons, 0, sizeof(cfg.beacons));
    if (doc["beacons"].is<JsonArray>()) {
        JsonArray arr = doc["beacons"].as<JsonArray>();
        int idx = 0;
        for (JsonObject b : arr) {
            if (idx >= MAX_EXTRA_BEACONS) break;
            cfg.beacons[idx].enabled  = b["enabled"] | false;
            strlcpy(cfg.beacons[idx].callsign, b["callsign"] | "", sizeof(cfg.beacons[idx].callsign));
            cfg.beacons[idx].ssid     = b["ssid"] | -1;
            cfg.beacons[idx].lat      = b["lat"] | 0.0f;
            cfg.beacons[idx].lon      = b["lon"] | 0.0f;
            cfg.beacons[idx].altitude = b["altitude"] | 0;
            const char* st = b["symbolTable"] | "/";
            cfg.beacons[idx].symbolTable = st[0];
            const char* sc = b["symbolChar"] | "y";
            cfg.beacons[idx].symbolChar  = sc[0];
            strlcpy(cfg.beacons[idx].comment, b["comment"] | "", sizeof(cfg.beacons[idx].comment));
            idx++;
        }
        cfg.beaconCount = idx;
    }

    Serial.println(F("[STORAGE] Configurações carregadas com sucesso"));
    return true;
}

void storageReset(AppConfig &cfg) {
    setDefaultConfig(cfg);
    storageSave(cfg);
    Serial.println(F("[STORAGE] Configurações resetadas para padrão"));
}
