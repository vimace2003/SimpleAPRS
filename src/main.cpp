// ============================================================
//  _____ _                 _        _    ____  ____  ____
// / ____(_)               | |      / \  |  _ \|  _ \/ ___|
// \___ \ _ _ __ ___  _ __ | | ___ / _ \ | |_) | |_) \___ \
//  ___) | | '_ ` _ \| '_ \| |/ _ / ___ \|  __/|  _ < ___) |
// |____/|_|_| |_| |_| .__/|_|\__/_/   \_\_|   |_| \_\____/
//                    |_|
//  Termômetro Inteligente WX com APRS-IS
//  ESP8266 | Open Source | 73!
// ============================================================
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <time.h>

// Habilita leitura de VCC interno (tensão de alimentação)
ADC_MODE(ADC_VCC);

#include "config.h"
#include "storage.h"
#include "sensors.h"
#include "display.h"
#include "aprs.h"
#include "weather.h"
#include "webserver.h"

// ── Variáveis globais ───────────────────────────────────────
static AppConfig config;
static unsigned long lastAprsSend   = 0;
static unsigned long lastWifiCheck  = 0;
static unsigned long lastOwmFetch   = 0;
static unsigned long lastAlertFetch = 0;
static unsigned long lastButtonTime = 0;
static bool alertActive             = false;
static bool wxAlertActive           = false;  // Alerta meteorológico INMET
static bool longPressHandled        = false;
static unsigned long buttonPressStart = 0;
static unsigned long wifiLostSince  = 0;      // WiFi Watchdog: momento da desconexão

// ── Forward declarations ────────────────────────────────────
void connectWiFi();
void syncNTP();
void checkAlerts();
void buzzerBeep(int duration);
void buzzerTone(int freq, int duration);
void buzzerAlertMelody(int idSeveridade);
void handleButton();
void printBanner();
void setupOTA();
void setupMDNS();
void serialConfigMenu();

// ════════════════════════════════════════════════════════════
//  SETUP
// ════════════════════════════════════════════════════════════
void setup() {
    // Inicializa Serial
    Serial.begin(115200);
    Serial.println();
    delay(500);
    printBanner();

    // Inicializa pinos
    pinMode(PIN_BUTTON, INPUT_PULLUP);
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);

    // Beep de inicialização
    buzzerBeep(BEEP_SHORT);

    // Inicializa storage e carrega config
    Serial.println(F("\n[BOOT] Inicializando LittleFS..."));
    storageInit();
    storageLoad(config);

    // Inicializa display
    Serial.println(F("[BOOT] Inicializando LCD..."));
    displayInit();
    displaySetConfig(&config);
    displayShowMessage("  SimpleAPRS WX ", "  Iniciando...  ", 2000);

    // Inicializa sensor
    Serial.println(F("[BOOT] Inicializando sensor DHT21..."));
    sensorsInit();

    // Conecta WiFi (tenta primária, depois secundária)
    // Se WiFi não está configurado, oferece menu Serial
    if (strlen(config.wifiSSID) == 0) {
        Serial.println(F("\n[BOOT] WiFi não configurado!"));
        Serial.println(F("[BOOT] Aguardando 10s — pressione qualquer tecla para configurar via Serial..."));
        displayShowMessage("WiFi nao config", "Serial: config  ", 5000);
        unsigned long waitStart = millis();
        bool userInput = false;
        while (millis() - waitStart < 10000) {
            if (Serial.available()) {
                while (Serial.available()) Serial.read(); // limpa buffer
                userInput = true;
                break;
            }
            delay(100);
        }
        if (userInput) {
            serialConfigMenu();
            storageSave(config);
        } else {
            Serial.println(F("[BOOT] Timeout — continuando sem WiFi. Configure pelo Dashboard após conectar."));
        }
    }

    Serial.println(F("[BOOT] Conectando WiFi..."));
    displayShowMessage("Conectando WiFi", config.wifiSSID, 1000);
    connectWiFi();

    if (WiFi.status() == WL_CONNECTED) {
        // Mostra em qual rede conectou
        char netBuf[17];
        snprintf(netBuf, sizeof(netBuf), "%-16s", WiFi.SSID().c_str());
        displayShowMessage("WiFi Conectado!", netBuf, 2000);
        // Sincroniza NTP
        Serial.println(F("[BOOT] Sincronizando NTP..."));
        syncNTP();

        // Inicializa mDNS (simpleaprs.local)
        Serial.println(F("[BOOT] Inicializando mDNS..."));
        setupMDNS();

        // Inicializa OTA (ArduinoOTA)
        Serial.println(F("[BOOT] Inicializando ArduinoOTA..."));
        setupOTA();

        // Inicializa APRS
        Serial.println(F("[BOOT] Inicializando APRS-IS..."));
        aprsInit(config);

        // Inicializa OpenWeatherMap
        Serial.println(F("[BOOT] Inicializando OpenWeatherMap..."));
        weatherInit();
        if (config.owmEnabled) {
            displayShowMessage("Buscando dados", "OpenWeather...", 1000);
            weatherFetch(config);
            lastOwmFetch = millis();
        }

        // Busca alertas meteorológicos (API INMET gratuita)
        if (config.alertsEnabled) {
            displayShowMessage("Buscando alertas", "INMET...", 1000);
            weatherFetchAlerts(config);
            lastAlertFetch = millis();
            // Verifica se há alertas para avisar o usuário
            AlertData &alerts = getAlertData();
            if (alerts.count > 0) {
                char alertMsg[17];
                snprintf(alertMsg, sizeof(alertMsg), "%d alerta(s)!", alerts.count);
                displayShowMessage("! ALERTA INMET !", alertMsg, 3000);
                // Melodia diferenciada por severidade
                buzzerAlertMelody(alerts.alerts[0].idSeveridade);
            }
        }

        // Inicializa WebServer
        Serial.println(F("[BOOT] Inicializando WebServer..."));
        webserverInit(config);

        // Mostra IP no LCD
        String ipStr = WiFi.localIP().toString();
        displayShowMessage("WiFi Conectado!", ipStr.c_str(), 3000);

        // Beep duplo de sucesso
        buzzerBeep(BEEP_SHORT);
        delay(100);
        buzzerBeep(BEEP_SHORT);
    } else {
        displayShowMessage("WiFi FALHOU!", "Modo offline...", 3000);
        buzzerBeep(BEEP_LONG);
    }

    // Primeira leitura do sensor
    delay(2000); // DHT precisa de tempo para estabilizar
    sensorsRead();

    Serial.println(F("\n[BOOT] ══════════════════════════════"));
    Serial.println(F("[BOOT]  SimpleAPRS WX iniciado!"));
    Serial.println(F("[BOOT] ══════════════════════════════\n"));
}

// ════════════════════════════════════════════════════════════
//  LOOP
// ════════════════════════════════════════════════════════════
void loop() {
    unsigned long now = millis();

    // ── ArduinoOTA handle ───────────────────────────────────
    ArduinoOTA.handle();

    // ── mDNS update ─────────────────────────────────────────
    MDNS.update();

    // ── Leitura do sensor ───────────────────────────────────
    sensorsRead();

    // ── Atualiza display ────────────────────────────────────
    displayUpdate();

    // ── Trata botão ─────────────────────────────────────────
    handleButton();

    // ── Verifica alertas ────────────────────────────────────
    checkAlerts();

    // ── Fetch OpenWeather periodicamente ────────────────────
    if (config.owmEnabled && WiFi.status() == WL_CONNECTED) {
        unsigned long owmIntervalMs = (unsigned long)config.owmInterval * 1000UL;
        if (now - lastOwmFetch >= owmIntervalMs || lastOwmFetch == 0) {
            Serial.println(F("[MAIN] Buscando dados OpenWeather..."));
            weatherFetch(config);
            lastOwmFetch = now;
        }
    }

    // ── Fetch Alertas INMET periodicamente ──────────────────
    if (config.alertsEnabled && WiFi.status() == WL_CONNECTED) {
        unsigned long alertIntervalMs = (unsigned long)config.alertsInterval * 1000UL;
        if (now - lastAlertFetch >= alertIntervalMs || lastAlertFetch == 0) {
            Serial.println(F("[MAIN] Buscando alertas INMET..."));
            bool ok = weatherFetchAlerts(config);
            lastAlertFetch = now;
            if (ok) {
                AlertData &alerts = getAlertData();
                if (alerts.count > 0 && !wxAlertActive) {
                    wxAlertActive = true;
                    // Alerta sonoro para alertas meteorológicos!
                    if (config.buzzerEnabled) {
                        Serial.printf("[ALERTA] %d alerta(s) meteorologico(s) ativo(s)!\n", alerts.count);
                        displayShowMessage("! ALERTA INMET !", alerts.alerts[0].descricao.substring(0, 16).c_str(), 3000);
                        // Melodia diferenciada por severidade
                        buzzerAlertMelody(alerts.alerts[0].idSeveridade);
                    }
                } else if (alerts.count == 0) {
                    wxAlertActive = false;
                }
            }
        }
    }

    // ── Envia APRS periodicamente ───────────────────────────
    unsigned long aprsIntervalMs = (unsigned long)config.aprsSendInterval * 1000UL;
    if (config.aprsEnabled && (now - lastAprsSend >= aprsIntervalMs || lastAprsSend == 0)) {
        if (WiFi.status() == WL_CONNECTED) {
            SensorData &data = getSensorData();
            WeatherData &wx = getWeatherData();
            if (data.valid) {
                Serial.println(F("[MAIN] Enviando pacote APRS-IS..."));
                char callBuf[17];
                snprintf(callBuf, sizeof(callBuf), "  %s-%d", config.aprsCallsign, config.aprsSsid);
                displayShowMessage("  Enviando APRS ", callBuf, 1500);
                if (aprsSendWeather(config, data, wx)) {
                    buzzerBeep(BEEP_SHORT); // Beep curto = TX ok
                }
                // Envia beacons extras de posição
                delay(500);  // Pequeno intervalo entre pacotes
                aprsSendExtraBeacons(config);
                lastAprsSend = now;
            }
        }
    }

    // ── Reconexão WiFi + Watchdog ─────────────────────────────
    if (now - lastWifiCheck >= WIFI_CHECK_INTERVAL) {
        lastWifiCheck = now;
        if (WiFi.status() != WL_CONNECTED) {
            // Marca início da desconexão
            if (wifiLostSince == 0) {
                wifiLostSince = now;
                Serial.println(F("[WIFI] WiFi desconectado, iniciando watchdog..."));
            }
            // Se WiFi perdido por mais de 5 minutos → reinicia ESP
            if (now - wifiLostSince >= WIFI_WATCHDOG_TIMEOUT) {
                Serial.println(F("[WATCHDOG] WiFi perdido por 5+ minutos! Reiniciando ESP..."));
                displayShowMessage("WiFi Watchdog", "Reiniciando...", 2000);
                delay(2000);
                ESP.restart();
            }
            Serial.printf("[WIFI] Tentando reconectar... (desconectado ha %lus)\n",
                          (now - wifiLostSince) / 1000);
            connectWiFi();
            if (WiFi.status() == WL_CONNECTED) {
                wifiLostSince = 0; // Reset watchdog
                // Reinicia mDNS e OTA após reconexão
                MDNS.begin("simpleaprs");
                Serial.println(F("[WIFI] Reconectado! mDNS reativado."));
            }
        } else {
            wifiLostSince = 0; // Reset se conectado
        }
    }

    // ── Handle WebServer ────────────────────────────────────
    webserverHandle();

    // Yield para o watchdog do ESP8266
    yield();
}

// ════════════════════════════════════════════════════════════
//  FUNÇÕES AUXILIARES
// ════════════════════════════════════════════════════════════

void connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.hostname("SimpleAPRS");

    // ── Tenta rede primária ─────────────────────────────────
    Serial.printf("[WIFI] Tentando rede primária: '%s'\n", config.wifiSSID);
    WiFi.begin(config.wifiSSID, config.wifiPassword);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    Serial.println();

    // ── Fallback para rede secundária ───────────────────────
    if (WiFi.status() != WL_CONNECTED && strlen(config.wifi2SSID) > 0) {
        Serial.printf("[WIFI] Primária falhou. Tentando secundária: '%s'\n", config.wifi2SSID);
        WiFi.disconnect();
        delay(200);
        WiFi.begin(config.wifi2SSID, config.wifi2Password);

        attempts = 0;
        while (WiFi.status() != WL_CONNECTED && attempts < 20) {
            delay(500);
            Serial.print(".");
            attempts++;
        }
        Serial.println();
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println(F("[WIFI] ✓ Conectado!"));
        Serial.printf("[WIFI] Rede: %s\n", WiFi.SSID().c_str());
        Serial.printf("[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("[WIFI] RSSI: %d dBm\n", WiFi.RSSI());
        Serial.printf("[WIFI] Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
    } else {
        Serial.println(F("[WIFI] ✗ Falha em ambas as redes!"));
    }
}

void syncNTP() {
    configTime(config.utcOffset * 3600, 0, NTP_SERVER, "time.nist.gov");
    Serial.printf("[NTP] Sincronizando (UTC%+d)...\n", config.utcOffset);

    time_t now = time(nullptr);
    int attempts = 0;
    while (now < 1000000000 && attempts < 20) {
        delay(300);
        now = time(nullptr);
        attempts++;
    }

    if (now > 1000000000) {
        struct tm *t = localtime(&now);
        Serial.printf("[NTP] ✓ Hora: %02d/%02d/%04d %02d:%02d:%02d\n",
                      t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                      t->tm_hour, t->tm_min, t->tm_sec);
    } else {
        Serial.println(F("[NTP] ✗ Falha na sincronização"));
    }
}

void checkAlerts() {
    SensorData &d = getSensorData();
    if (!d.valid || !config.buzzerEnabled) return;

    bool shouldAlert = false;

    if (d.temperature >= config.tempAlertHigh) {
        shouldAlert = true;
        if (!alertActive) Serial.printf("[ALERTA] Temperatura ALTA: %.1f°C >= %.1f°C\n", d.temperature, config.tempAlertHigh);
    }
    if (d.temperature <= config.tempAlertLow) {
        shouldAlert = true;
        if (!alertActive) Serial.printf("[ALERTA] Temperatura BAIXA: %.1f°C <= %.1f°C\n", d.temperature, config.tempAlertLow);
    }
    if (d.humidity >= config.humiAlertHigh) {
        shouldAlert = true;
        if (!alertActive) Serial.printf("[ALERTA] Umidade ALTA: %.1f%% >= %.1f%%\n", d.humidity, config.humiAlertHigh);
    }
    if (d.humidity <= config.humiAlertLow) {
        shouldAlert = true;
        if (!alertActive) Serial.printf("[ALERTA] Umidade BAIXA: %.1f%% <= %.1f%%\n", d.humidity, config.humiAlertLow);
    }

    if (shouldAlert && !alertActive) {
        alertActive = true;
        // 3 beeps de alerta
        for (int i = 0; i < 3; i++) {
            buzzerBeep(BEEP_SHORT);
            delay(100);
        }
    } else if (!shouldAlert) {
        alertActive = false;
    }
}

void handleButton() {
    bool pressed = (digitalRead(PIN_BUTTON) == LOW);
    unsigned long now = millis();

    if (pressed) {
        if (buttonPressStart == 0) {
            buttonPressStart = now;
            longPressHandled = false;
        }
        // Long press: 3 segundos → reset min/max
        if (!longPressHandled && (now - buttonPressStart >= 3000)) {
            longPressHandled = true;
            sensorsResetMinMax();
            displayShowMessage("  Min/Max Reset ", "                ", 1500);
            buzzerBeep(BEEP_LONG);
            Serial.println(F("[BTN] Long press → Reset Min/Max"));
        }
    } else {
        if (buttonPressStart > 0) {
            unsigned long pressDuration = now - buttonPressStart;
            buttonPressStart = 0;

            // Short press: troca tela (só se não foi long press)
            if (!longPressHandled && pressDuration >= 50 && (now - lastButtonTime >= DEBOUNCE_DELAY)) {
                lastButtonTime = now;
                displayNextScreen();
                buzzerBeep(BEEP_SHORT);
                Serial.printf("[BTN] Tela: %d\n", displayGetCurrentScreen() + 1);
            }
        }
    }
}

void buzzerBeep(int duration) {
    if (!config.buzzerEnabled) return;
    digitalWrite(PIN_BUZZER, HIGH);
    delay(duration);
    digitalWrite(PIN_BUZZER, LOW);
}

void buzzerTone(int freq, int duration) {
    if (!config.buzzerEnabled) return;
    tone(PIN_BUZZER, freq, duration);
}

// ── Melodias diferenciadas por severidade INMET ─────────────
void buzzerAlertMelody(int idSeveridade) {
    if (!config.buzzerEnabled) return;
    switch (idSeveridade) {
        case 6:  // Perigo Potencial: 1 beep curto
            buzzerTone(1500, 150);
            delay(200);
            break;
        case 7:  // Perigo: 2 beeps médios
            buzzerTone(2000, 200);
            delay(150);
            buzzerTone(2000, 200);
            delay(200);
            break;
        case 8:  // Grande Perigo: sirene rápida (3 tons ascendentes)
            buzzerTone(1500, 150);
            delay(80);
            buzzerTone(2000, 150);
            delay(80);
            buzzerTone(2500, 150);
            delay(80);
            buzzerTone(2500, 300);
            delay(200);
            break;
        default: // Desconhecido: 1 beep padrão
            buzzerBeep(BEEP_SHORT);
            break;
    }
}

// ── Setup ArduinoOTA ────────────────────────────────────────
void setupOTA() {
    ArduinoOTA.setHostname("SimpleAPRS");
    ArduinoOTA.setPort(8266);

    ArduinoOTA.onStart([]() {
        String type = (ArduinoOTA.getCommand() == U_FLASH) ? "firmware" : "filesystem";
        Serial.printf("[OTA] Iniciando update (%s)...\n", type.c_str());
        displayShowMessage("OTA Update", "Iniciando...", 60000);
    });

    ArduinoOTA.onEnd([]() {
        Serial.println(F("\n[OTA] Concluido!"));
        displayShowMessage("OTA Concluido!", "Reiniciando...", 3000);
    });

    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        int pct = progress / (total / 100);
        Serial.printf("[OTA] Progresso: %u%%\r", pct);
        char buf[17];
        snprintf(buf, sizeof(buf), "Progresso: %3d%%", pct);
        displayShowMessage("OTA Update", buf, 60000);
    });

    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("[OTA] Erro[%u]: ", error);
        const char *msg = "Desconhecido";
        if (error == OTA_AUTH_ERROR)         msg = "Auth falhou";
        else if (error == OTA_BEGIN_ERROR)   msg = "Begin falhou";
        else if (error == OTA_CONNECT_ERROR) msg = "Connect falhou";
        else if (error == OTA_RECEIVE_ERROR) msg = "Receive falhou";
        else if (error == OTA_END_ERROR)     msg = "End falhou";
        Serial.println(msg);
        displayShowMessage("OTA ERRO!", msg, 3000);
    });

    ArduinoOTA.begin();
    Serial.println(F("[OTA] ArduinoOTA pronto (porta 8266)"));
}

// ── Setup mDNS ──────────────────────────────────────────────
void setupMDNS() {
    if (MDNS.begin("simpleaprs")) {
        MDNS.addService("http", "tcp", 80);
        Serial.println(F("[mDNS] Iniciado: http://simpleaprs.local/"));
    } else {
        Serial.println(F("[mDNS] Falha ao iniciar!"));
    }
}

// ── Menu Serial para configuração inicial ───────────────────
void serialConfigMenu() {
    Serial.println(F("\n══════════════════════════════════════"));
    Serial.println(F("  SimpleAPRS - Configuração Inicial"));
    Serial.println(F("══════════════════════════════════════"));
    Serial.setTimeout(30000); // 30s timeout por campo

    // WiFi Primário
    Serial.print(F("\nSSID Primário: "));
    String ssid = Serial.readStringUntil('\n');
    ssid.trim();
    if (ssid.length() > 0) {
        strlcpy(config.wifiSSID, ssid.c_str(), sizeof(config.wifiSSID));
        Serial.printf("  → '%s'\n", config.wifiSSID);
    }

    Serial.print(F("Senha Primária: "));
    String pass = Serial.readStringUntil('\n');
    pass.trim();
    if (pass.length() > 0) {
        strlcpy(config.wifiPassword, pass.c_str(), sizeof(config.wifiPassword));
        Serial.println(F("  → (salva)"));
    }

    // WiFi Secundário (opcional)
    Serial.print(F("SSID Secundário (Enter para pular): "));
    String ssid2 = Serial.readStringUntil('\n');
    ssid2.trim();
    if (ssid2.length() > 0) {
        strlcpy(config.wifi2SSID, ssid2.c_str(), sizeof(config.wifi2SSID));
        Serial.printf("  → '%s'\n", config.wifi2SSID);

        Serial.print(F("Senha Secundária: "));
        String pass2 = Serial.readStringUntil('\n');
        pass2.trim();
        if (pass2.length() > 0) {
            strlcpy(config.wifi2Password, pass2.c_str(), sizeof(config.wifi2Password));
            Serial.println(F("  → (salva)"));
        }
    }

    // Indicativo APRS (opcional)
    Serial.printf("\nIndicativo APRS (atual: %s, Enter para manter): ", config.aprsCallsign);
    String call = Serial.readStringUntil('\n');
    call.trim();
    if (call.length() > 0) {
        call.toUpperCase();
        strlcpy(config.aprsCallsign, call.c_str(), sizeof(config.aprsCallsign));
        Serial.printf("  → '%s'\n", config.aprsCallsign);
    }

    // Passcode APRS (opcional)
    Serial.printf("Passcode APRS (atual: %s, Enter para manter): ", config.aprsPasscode);
    String passcode = Serial.readStringUntil('\n');
    passcode.trim();
    if (passcode.length() > 0) {
        strlcpy(config.aprsPasscode, passcode.c_str(), sizeof(config.aprsPasscode));
        Serial.println(F("  → (salvo)"));
    }

    Serial.println(F("\n══════════════════════════════════════"));
    Serial.println(F("  Configuração salva! Continuando boot..."));
    Serial.println(F("  Ajustes adicionais disponíveis via Dashboard."));
    Serial.println(F("══════════════════════════════════════\n"));
    Serial.setTimeout(1000); // Restaura timeout padrão
}

void printBanner() {
    Serial.println(F(""));
    Serial.println(F("╔══════════════════════════════════════════╗"));
    Serial.println(F("║     SimpleAPRS WX - Termômetro Intel.    ║"));
    Serial.printf(  "║     Indicativo: %-25s ║\n",
                    (String(config.aprsCallsign) + "-" + String(config.aprsSsid)).c_str());
    Serial.println(F("║     Hardware: ESP8266 + DHT21             ║"));
    Serial.println(F("╠══════════════════════════════════════════╣"));
    Serial.printf(  "║     Versão: %-29s ║\n", VERSION);
    Serial.println(F("║     73!                                   ║"));
    Serial.println(F("║     mDNS: http://simpleaprs.local/        ║"));
    Serial.println(F("║     OTA:  porta 8266                      ║"));
    Serial.println(F("╚══════════════════════════════════════════╝"));
    Serial.println(F(""));
    Serial.println(F("[BOOT] Pinos configurados:"));
    Serial.printf(  "[BOOT]   DHT21  → GPIO%d (D5)\n", PIN_DHT);
    Serial.printf(  "[BOOT]   SDA    → GPIO%d (D3)\n", PIN_SDA);
    Serial.printf(  "[BOOT]   SCL    → GPIO%d (D4)\n", PIN_SCL);
    Serial.printf(  "[BOOT]   Botão  → GPIO%d (D1)\n", PIN_BUTTON);
    Serial.printf(  "[BOOT]   Buzzer → GPIO%d (D0)\n", PIN_BUZZER);
}