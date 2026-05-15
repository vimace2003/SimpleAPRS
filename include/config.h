// ============================================================
// SimpleAPRS - config.h
// Definições de hardware, constantes e estruturas de dados
// ============================================================
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ── Versão ──────────────────────────────────────────────────
#ifndef VERSION
#define VERSION "1.0.0"
#endif


// ── Pinos do Hardware ───────────────────────────────────────
#define PIN_DHT       14   // GPIO14 = D5 → DHT21 (AM2301)
#define PIN_SDA        0   // GPIO0  = D3 → LCD I2C SDA
#define PIN_SCL        2   // GPIO2  = D4 → LCD I2C SCL
#define PIN_BUTTON     5   // GPIO5  = D1 → Botão (pull-up)
#define PIN_BUZZER    16   // GPIO16 = D0 → Buzzer
#define PIN_ANEMO      12   // GPIO12 = D6 → Anemômetro (reed switch)

// ── Tipo do Sensor DHT ──────────────────────────────────────
#define DHT_TYPE      DHT21

// ── LCD ─────────────────────────────────────────────────────
#define LCD_ADDR      0x27  // Endereço I2C padrão (0x27 ou 0x3F)
#define LCD_COLS      16
#define LCD_ROWS       2

// ── Intervalos (milissegundos) ──────────────────────────────
#define SENSOR_READ_INTERVAL     5000     // Leitura do sensor a cada 5s
#define APRS_SEND_INTERVAL       600000   // Envio APRS a cada 10min
#define LCD_AUTO_ROTATE_INTERVAL 5000     // Rotação automática LCD 5s
#define NTP_SYNC_INTERVAL        3600000  // Sincroniza NTP a cada 1h
#define WIFI_CHECK_INTERVAL      30000    // Verifica WiFi a cada 30s
#define OWM_FETCH_INTERVAL       300000   // Fetch OpenWeather a cada 5min
#define ALERT_FETCH_INTERVAL     600000   // Fetch alertas a cada 10min
#define DEBOUNCE_DELAY           250      // Debounce do botão 250ms

// ── APRS-IS ─────────────────────────────────────────────────
#define APRS_SERVER_DEFAULT     "rotate.aprs2.net"
#define APRS_PORT_DEFAULT       14580
#define APRS_MAX_PACKET_LEN     256

// ── Número total de telas do LCD ────────────────────────────
#define LCD_NUM_SCREENS  14

// ── Tendência barométrica ───────────────────────────────────
#define PRESSURE_HISTORY_SIZE  6   // 6 leituras = 30 min com intervalo OWM de 5min
#define PRESSURE_TREND_UP     1.0f // hPa/30min: subindo
#define PRESSURE_TREND_DOWN  -1.0f // hPa/30min: descendo

// ── WiFi Watchdog ───────────────────────────────────────────
#define WIFI_WATCHDOG_TIMEOUT  300000  // 5 minutos em ms

// ── Limites de alerta (padrão) ──────────────────────────────
#define TEMP_ALERT_HIGH_DEFAULT  35.0f
#define TEMP_ALERT_LOW_DEFAULT    5.0f
#define HUMI_ALERT_HIGH_DEFAULT  85.0f
#define HUMI_ALERT_LOW_DEFAULT   20.0f

// ── Buzzer tones ────────────────────────────────────────────
#define BEEP_SHORT    80    // ms
#define BEEP_LONG     300   // ms
#define BEEP_FREQ     2000  // Hz

// ── NTP ─────────────────────────────────────────────────────
#define NTP_SERVER    "pool.ntp.org"
#define UTC_OFFSET    -3    // BRT padrão

// ── Tamanho max do JSON config ──────────────────────────────
#define CONFIG_JSON_SIZE  4096

// ── Beacons extras de posição ───────────────────────────────
#define MAX_EXTRA_BEACONS  3
#define BEACON_COMMENT_MAX 128  // Tamanho máximo do comentário APRS (ASCII)

// ── Estrutura de dados dos sensores ─────────────────────────
struct SensorData {
    float temperature;      // °C
    float humidity;         // %
    float heatIndex;        // °C
    float dewPoint;         // °C
    float tempFahrenheit;   // °F (para APRS)
    float absHumidity;      // g/m³
    String comfortLevel;    // Nível de conforto textual
    bool  valid;            // Leitura válida?
    unsigned long timestamp;// millis() da última leitura
    // Histórico min/max
    float tempMin;
    float tempMax;
    float humiMin;
    float humiMax;
    unsigned long tempMinTime;
    unsigned long tempMaxTime;
    unsigned long humiMinTime;
    unsigned long humiMaxTime;
    // Anemômetro
    float windSpeed;        // m/s (local, calculado)
    unsigned long windLastSample; // timestamp da última amostra
};

// ── Estrutura de dados do OpenWeatherMap ─────────────────────
struct WeatherData {
    // Vento
    float windSpeed;        // m/s
    float windGust;         // m/s
    int   windDeg;          // graus (0-360)
    // Pressão
    float pressure;         // hPa
    // Nuvens
    int   clouds;           // % cobertura
    // Visibilidade
    int   visibility;       // metros
    // Chuva
    float rain1h;           // mm última 1h
    float rain3h;           // mm últimas 3h
    // Descrição
    String description;     // "céu limpo", "nublado", etc.
    String icon;            // código do ícone OWM
    int   weatherId;        // ID da condição (para ícones)
    // Sol
    unsigned long sunrise;  // UTC epoch
    unsigned long sunset;   // UTC epoch
    // Temp do OWM (para comparação)
    float owmTemp;          // °C do OWM
    float owmFeelsLike;     // °C sensação OWM
    float owmHumidity;      // % do OWM
    // Validade
    bool  valid;
    unsigned long timestamp;// millis() do último fetch
};

// ── Estrutura de dados de alertas meteorológicos (INMET) ─────
#define MAX_ALERTS 3  // Máximo de alertas simultâneos armazenados
struct AlertInfo {
    String descricao;      // Ex: "Chuvas Intensas"
    String severidade;     // "Perigo Potencial", "Perigo", "Grande Perigo"
    String riscos;         // Descrição dos riscos
    String instrucoes;     // Instruções de segurança
    String cor;            // Cor do alerta (#FFFE00, #F96602, #CC0000)
    String inicio;         // Ex: "2026-04-12 09:55"
    String fim;            // Ex: "2026-04-13 10:00"
    int    idSeveridade;   // 6=Potencial, 7=Perigo, 8=Grande Perigo
};

struct AlertData {
    AlertInfo alerts[MAX_ALERTS];
    int count;              // Número de alertas ativos (0 a MAX_ALERTS)
    bool valid;             // Se o fetch foi bem-sucedido
    unsigned long timestamp;// millis() do último fetch
};

// ── Estrutura de beacon extra de posição ─────────────────────
struct BeaconExtra {
    bool  enabled;
    char  callsign[10];         // Ex: "N0CALL"
    int   ssid;                 // 0-15 (-1 = sem SSID)
    float lat;                  // Decimal degrees
    float lon;
    int   altitude;             // metros
    char  symbolTable;          // '/' primária, '\\' secundária
    char  symbolChar;           // Ex: 'y' (House w/ Yagi)
    char  comment[BEACON_COMMENT_MAX + 1];
};

// ── Estrutura de configuração persistente ───────────────────
struct AppConfig {
    // WiFi Primário
    char wifiSSID[33];
    char wifiPassword[65];
    // WiFi Secundário (fallback)
    char wifi2SSID[33];
    char wifi2Password[65];
    // APRS
    char aprsCallsign[10];
    int  aprsSsid;
    char aprsPasscode[6];
    char aprsServer[64];
    int  aprsPort;
    char aprsComment[64];
    float aprsLat;
    float aprsLon;
    int  aprsAltitude;        // metros
    int  aprsSendInterval;    // segundos
    bool aprsEnabled;
    // Alertas
    float tempAlertHigh;
    float tempAlertLow;
    float humiAlertHigh;
    float humiAlertLow;
    bool  buzzerEnabled;
    // Display
    int   lcdRotateInterval;  // segundos
    bool  lcdBacklight;
    // NTP
    int   utcOffset;          // horas
    // OpenWeatherMap
    char  owmApiKey[48];
    bool  owmEnabled;
    int   owmInterval;        // segundos
    // Alertas meteorológicos (API INMET gratuita)
    bool  alertsEnabled;      // Ativa busca de alertas INMET
    int   alertsInterval;     // segundos entre fetches
    char  alertsRegion[32];   // Filtro de mesorregião INMET (ex: "Grande Florian")
    // Beacons extras de posição
    BeaconExtra beacons[MAX_EXTRA_BEACONS];
    int   beaconCount;          // Quantos beacons extras estão cadastrados (0 a MAX)
    // Geral
    char  stationName[32];
};

// ── Valores padrão da configuração ──────────────────────────
inline void setDefaultConfig(AppConfig &cfg) {
    // WiFi — vazios: configurar via Serial ou Dashboard
    memset(cfg.wifiSSID, 0, sizeof(cfg.wifiSSID));
    memset(cfg.wifiPassword, 0, sizeof(cfg.wifiPassword));
    memset(cfg.wifi2SSID, 0, sizeof(cfg.wifi2SSID));
    memset(cfg.wifi2Password, 0, sizeof(cfg.wifi2Password));
    // APRS — genéricos: configurar via Dashboard
    strncpy(cfg.aprsCallsign, "N0CALL", sizeof(cfg.aprsCallsign));
    cfg.aprsSsid = 13;
    strncpy(cfg.aprsPasscode, "0", sizeof(cfg.aprsPasscode));
    strncpy(cfg.aprsServer, APRS_SERVER_DEFAULT, sizeof(cfg.aprsServer));
    cfg.aprsPort = APRS_PORT_DEFAULT;
    strncpy(cfg.aprsComment, "SimpleAPRS WX Station", sizeof(cfg.aprsComment));
    cfg.aprsLat = 0.0f;
    cfg.aprsLon = 0.0f;
    cfg.aprsAltitude = 0;
    cfg.aprsSendInterval = 600; // 10 minutos
    cfg.aprsEnabled = false;    // Desabilitado até configurar
    cfg.tempAlertHigh = TEMP_ALERT_HIGH_DEFAULT;
    cfg.tempAlertLow  = TEMP_ALERT_LOW_DEFAULT;
    cfg.humiAlertHigh = HUMI_ALERT_HIGH_DEFAULT;
    cfg.humiAlertLow  = HUMI_ALERT_LOW_DEFAULT;
    cfg.buzzerEnabled = true;
    cfg.lcdRotateInterval = 5;
    cfg.lcdBacklight = true;
    cfg.utcOffset = UTC_OFFSET;
    // OWM — vazio: configurar via Dashboard
    memset(cfg.owmApiKey, 0, sizeof(cfg.owmApiKey));
    cfg.owmEnabled = false;     // Desabilitado até inserir API key
    cfg.owmInterval = 300; // 5 minutos
    cfg.alertsEnabled = true;
    cfg.alertsInterval = 600; // 10 minutos
    memset(cfg.alertsRegion, 0, sizeof(cfg.alertsRegion)); // Vazio = sem filtro regional
    // Sem beacons extras por padrão
    cfg.beaconCount = 0;
    memset(cfg.beacons, 0, sizeof(cfg.beacons));
    strncpy(cfg.stationName, "SimpleAPRS WX", sizeof(cfg.stationName));
}

#endif // CONFIG_H
