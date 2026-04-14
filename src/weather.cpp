// ============================================================
// SimpleAPRS - weather.cpp
// OpenWeatherMap API: fetch HTTP + parse JSON
// ============================================================
#include "weather.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>

static WeatherData wData;
static AlertData aData;

// ── Direção do vento em texto ───────────────────────────────
String weatherWindDirection(int degrees) {
    if (degrees < 0) return "---";
    const char* dirs[] = {"N","NNE","NE","ENE","E","ESE","SE","SSE",
                          "S","SSO","SO","OSO","O","ONO","NO","NNO"};
    int idx = (int)((degrees + 11.25f) / 22.5f) % 16;
    return String(dirs[idx]);
}

// ── Descrição em PT baseada no weatherId ────────────────────
String weatherDescriptionPT(int id) {
    // Grupo 2xx: Tempestade
    if (id >= 200 && id < 300) {
        if (id == 200) return "Tormenta leve";
        if (id == 201) return "Tormenta";
        if (id == 202) return "Tormenta forte";
        if (id == 210) return "Trovoada leve";
        if (id == 211) return "Trovoada";
        if (id == 212) return "Trovoada forte";
        return "Tempestade";
    }
    // Grupo 3xx: Garoa
    if (id >= 300 && id < 400) {
        if (id == 300) return "Garoa leve";
        if (id == 301) return "Garoa";
        if (id == 302) return "Garoa forte";
        return "Chuvisco";
    }
    // Grupo 5xx: Chuva
    if (id >= 500 && id < 600) {
        if (id == 500) return "Chuva leve";
        if (id == 501) return "Chuva moderada";
        if (id == 502) return "Chuva forte";
        if (id == 503) return "Chuva intensa";
        if (id == 504) return "Chuva extrema";
        if (id == 511) return "Chuva congelante";
        if (id >= 520) return "Pancada chuva";
        return "Chuva";
    }
    // Grupo 6xx: Neve
    if (id >= 600 && id < 700) {
        if (id == 600) return "Neve leve";
        if (id == 601) return "Neve";
        if (id == 602) return "Neve forte";
        if (id == 611) return "Granizo";
        if (id == 615 || id == 616) return "Chuva e neve";
        return "Neve";
    }
    // Grupo 7xx: Atmosfera
    if (id >= 700 && id < 800) {
        if (id == 701) return "Nevoa";
        if (id == 711) return "Fumaca";
        if (id == 721) return "Neblina";
        if (id == 731 || id == 761) return "Poeira";
        if (id == 741) return "Nevoeiro";
        if (id == 751) return "Areia";
        if (id == 762) return "Cinza vulcanica";
        if (id == 771) return "Rajada forte";
        if (id == 781) return "Tornado!";
        return "Neblina";
    }
    // Grupo 800: Limpo
    if (id == 800) return "Ceu limpo";
    // Grupo 80x: Nuvens
    if (id == 801) return "Poucas nuvens";
    if (id == 802) return "Parc. nublado";
    if (id == 803) return "Nuvens quebrad.";
    if (id == 804) return "Nublado";

    return "Desconhecido";
}

void weatherInit() {
    wData.windSpeed   = 0;
    wData.windGust    = 0;
    wData.windDeg     = -1;
    wData.pressure    = 0;
    wData.clouds      = 0;
    wData.visibility  = 0;
    wData.rain1h      = 0;
    wData.rain3h      = 0;
    wData.description = "Aguardando...";
    wData.icon        = "";
    wData.weatherId   = 0;
    wData.sunrise     = 0;
    wData.sunset      = 0;
    wData.owmTemp     = 0;
    wData.owmFeelsLike= 0;
    wData.owmHumidity = 0;
    wData.valid       = false;
    wData.timestamp   = 0;

    // Inicializa dados de alertas
    aData.count     = 0;
    aData.valid     = false;
    aData.timestamp = 0;
    for (int i = 0; i < MAX_ALERTS; i++) {
        aData.alerts[i].descricao  = "";
        aData.alerts[i].severidade = "";
        aData.alerts[i].riscos     = "";
        aData.alerts[i].instrucoes = "";
        aData.alerts[i].cor        = "";
        aData.alerts[i].inicio     = "";
        aData.alerts[i].fim        = "";
        aData.alerts[i].idSeveridade = 0;
    }

    Serial.println(F("[OWM] OpenWeatherMap inicializado"));
    Serial.println(F("[INMET] API de alertas INMET inicializada (gratuita)"));
}

// ── Fetch dados da API ──────────────────────────────────────
bool weatherFetch(AppConfig &cfg) {
    if (!cfg.owmEnabled || strlen(cfg.owmApiKey) < 10) {
        Serial.println(F("[OWM] Desabilitado ou API key ausente"));
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[OWM] Sem WiFi, abortando fetch"));
        return false;
    }

    // Constrói URL usando coordenadas da estação
    char url[256];
    snprintf(url, sizeof(url),
             "http://api.openweathermap.org/data/2.5/weather?lat=%.4f&lon=%.4f&appid=%s&units=metric&lang=pt_br",
             cfg.aprsLat, cfg.aprsLon, cfg.owmApiKey);

    Serial.printf("[OWM] Fetching: lat=%.4f lon=%.4f\n", cfg.aprsLat, cfg.aprsLon);

    WiFiClient client;
    HTTPClient http;
    http.setTimeout(10000);

    if (!http.begin(client, url)) {
        Serial.println(F("[OWM] ERRO: Falha ao iniciar HTTP"));
        return false;
    }

    int httpCode = http.GET();

    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("[OWM] ERRO: HTTP code %d\n", httpCode);
        http.end();
        return false;
    }

    String payload = http.getString();
    http.end();

    // Parse JSON
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
        Serial.printf("[OWM] ERRO JSON: %s\n", error.c_str());
        return false;
    }

    // Extrai dados
    // Wind
    wData.windSpeed = doc["wind"]["speed"] | 0.0f;
    wData.windGust  = doc["wind"]["gust"]  | 0.0f;
    wData.windDeg   = doc["wind"]["deg"]   | -1;

    // Pressão
    wData.pressure  = doc["main"]["pressure"] | 0.0f;

    // Nuvens
    wData.clouds    = doc["clouds"]["all"] | 0;

    // Visibilidade
    wData.visibility = doc["visibility"] | 0;

    // Chuva (pode não existir)
    wData.rain1h = 0;
    wData.rain3h = 0;
    if (doc["rain"].is<JsonObject>()) {
        wData.rain1h = doc["rain"]["1h"] | 0.0f;
        wData.rain3h = doc["rain"]["3h"] | 0.0f;
    }

    // Descrição e ícone
    if (doc["weather"][0].is<JsonObject>()) {
        const char* desc = doc["weather"][0]["description"] | "N/A";
        wData.description = String(desc);
        const char* ico = doc["weather"][0]["icon"] | "";
        wData.icon = String(ico);
        wData.weatherId = doc["weather"][0]["id"] | 0;
    }

    // Sol
    wData.sunrise = doc["sys"]["sunrise"] | 0UL;
    wData.sunset  = doc["sys"]["sunset"]  | 0UL;

    // Temp OWM (para comparar com DHT)
    wData.owmTemp      = doc["main"]["temp"]       | 0.0f;
    wData.owmFeelsLike = doc["main"]["feels_like"] | 0.0f;
    wData.owmHumidity  = doc["main"]["humidity"]   | 0.0f;

    wData.valid     = true;
    wData.timestamp = millis();

    // Atualiza histórico de pressão para tendência barométrica
    pressureTrendUpdate(wData.pressure);

    // Debug serial completo
    Serial.println(F("┌──────────────────────────────────────────┐"));
    Serial.println(F("│       OpenWeatherMap - Dados Recebidos    │"));
    Serial.println(F("├──────────────────────────────────────────┤"));
    Serial.printf("│ Tempo:      %-28s │\n", wData.description.c_str());
    Serial.printf("│ Temp OWM:   %.1f°C (Sens. %.1f°C)          │\n", wData.owmTemp, wData.owmFeelsLike);
    Serial.printf("│ Umid OWM:   %.0f%%                          │\n", wData.owmHumidity);
    Serial.printf("│ Pressão:    %.0f hPa                       │\n", wData.pressure);
    Serial.printf("│ Vento:      %.1f m/s %s (%d°)             │\n",
                  wData.windSpeed, weatherWindDirection(wData.windDeg).c_str(), wData.windDeg);
    Serial.printf("│ Rajada:     %.1f m/s                       │\n", wData.windGust);
    Serial.printf("│ Nuvens:     %d%%                            │\n", wData.clouds);
    Serial.printf("│ Visibilid.: %d m                          │\n", wData.visibility);
    if (wData.rain1h > 0) {
        Serial.printf("│ Chuva 1h:   %.1f mm                       │\n", wData.rain1h);
    }

    // Formata nascer/pôr do sol
    if (wData.sunrise > 0) {
        time_t sr = wData.sunrise;
        struct tm *tsr = localtime(&sr);
        time_t ss = wData.sunset;
        struct tm *tss = localtime(&ss);
        Serial.printf("│ Nascer sol: %02d:%02d                         │\n", tsr->tm_hour, tsr->tm_min);
        Serial.printf("│ Pôr do sol: %02d:%02d                         │\n", tss->tm_hour, tss->tm_min);
    }
    Serial.println(F("└──────────────────────────────────────────┘"));

    return true;
}

WeatherData& getWeatherData() {
    return wData;
}

AlertData& getAlertData() {
    return aData;
}

// ── Texto de severidade do alerta (para LCD curto) ──────────
static String severidadeCurta(int idSev) {
    switch (idSev) {
        case 6: return "POTENCIAL";
        case 7: return "PERIGO";
        case 8: return "GRANDE PERIGO";
        default: return "ALERTA";
    }
}

// ── Retorna comentário APRS baseado no alerta ativo ─────────
String getActiveAlertComment() {
    if (aData.valid && aData.count > 0) {
        // Usa o alerta de maior severidade
        int maxSev = 0;
        int maxIdx = 0;
        for (int i = 0; i < aData.count; i++) {
            if (aData.alerts[i].idSeveridade > maxSev) {
                maxSev = aData.alerts[i].idSeveridade;
                maxIdx = i;
            }
        }
        String comment = "INMET:" + aData.alerts[maxIdx].severidade + " " + aData.alerts[maxIdx].descricao;
        // Limita a 62 chars (campo APRS comment)
        if (comment.length() > 62) comment = comment.substring(0, 62);
        return comment;
    }
    return ""; // Sem alerta ativo, retorna vazio
}

// ── Mesorregião da estação (para filtro RSS INMET) ──────────
// A API RSS do INMET lista áreas afetadas por mesorregião.
// Configurável via Dashboard (campo alertsRegion).
// Se vazio, aceita todos os alertas do Brasil.

// ── Helper: extrai conteúdo entre tags HTML <td>...</td> ────
static String extractTdAfterTh(const String &block, const String &thLabel) {
    // Procura: <th align="left">thLabel</th><td>VALOR</td>
    int thPos = block.indexOf(thLabel);
    if (thPos < 0) return "";
    int tdStart = block.indexOf("<td>", thPos);
    if (tdStart < 0) return "";
    tdStart += 4; // pula "<td>"
    int tdEnd = block.indexOf("</td>", tdStart);
    if (tdEnd < 0 || tdEnd - tdStart > 500) return "";
    return block.substring(tdStart, tdEnd);
}

// ── Helper: mapeia severidade texto → id numérico ───────────
static int severidadeToId(const String &sev) {
    if (sev.indexOf("Grande") >= 0) return 8;
    // "Perigo" sem "Potencial" e sem "Grande"
    if (sev.indexOf("Perigo") >= 0 && sev.indexOf("Potencial") < 0) return 7;
    return 6; // Perigo Potencial ou desconhecido
}

// ── Helper: mapeia severidade → cor ─────────────────────────
static String severidadeToCor(int idSev) {
    switch (idSev) {
        case 8: return "#CC0000";  // Grande Perigo: vermelho
        case 7: return "#F96602";  // Perigo: laranja
        default: return "#FFFE00"; // Potencial: amarelo
    }
}

// ── Fetch alertas via RSS do INMET (streaming, sem carregar tudo na RAM) ─
bool weatherFetchAlerts(AppConfig &cfg) {
    if (!cfg.alertsEnabled) {
        Serial.println(F("[INMET] Alertas desabilitados"));
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[INMET] Sem WiFi, abortando fetch"));
        return false;
    }

    Serial.println(F("[INMET] Buscando alertas RSS em apiprevmet3.inmet.gov.br/avisos/rss ..."));

    WiFiClient client;
    HTTPClient http;
    http.setTimeout(20000);  // INMET pode ser lento

    // RSS público e gratuito — lista todos os alertas ativos do Brasil
    if (!http.begin(client, "http://apiprevmet3.inmet.gov.br/avisos/rss")) {
        Serial.println(F("[INMET] ERRO: Falha ao iniciar HTTP"));
        return false;
    }

    int httpCode = http.GET();

    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("[INMET] ERRO: HTTP code %d\n", httpCode);
        http.end();
        aData.count = 0;
        aData.valid = false;
        aData.timestamp = millis();
        return false;
    }

    // ── Leitura via stream (chunked) para não estourar a RAM ──
    // Estratégia: lemos o XML em blocos, acumulamos num buffer
    // circular e processamos <item>...</item> completos.
    WiFiClient *stream = http.getStreamPtr();
    if (!stream) {
        Serial.println(F("[INMET] ERRO: Stream nulo"));
        http.end();
        return false;
    }

    // Limpa alertas anteriores
    int alertIdx = 0;
    for (int i = 0; i < MAX_ALERTS; i++) {
        aData.alerts[i].descricao  = "";
        aData.alerts[i].severidade = "";
        aData.alerts[i].riscos     = "";
        aData.alerts[i].instrucoes = "";
        aData.alerts[i].cor        = "";
        aData.alerts[i].inicio     = "";
        aData.alerts[i].fim        = "";
        aData.alerts[i].idSeveridade = 0;
    }

    // Buffer para acumular dados do stream
    // Cada <item> do RSS tem ~1-3KB; usamos buffer de 4KB
    const int BUF_SIZE = 4096;
    String buffer;
    buffer.reserve(BUF_SIZE + 512);

    bool insideItem = false;
    int itemStart = -1;
    unsigned long streamTimeout = millis() + 25000; // timeout global de 25s
    int totalBytesRead = 0;

    while (http.connected() && (stream->available() || stream->connected())) {
        // Timeout de segurança
        if (millis() > streamTimeout) {
            Serial.println(F("[INMET] Timeout de leitura do stream"));
            break;
        }

        // Já encontramos alertas suficientes?
        if (alertIdx >= MAX_ALERTS) {
            Serial.println(F("[INMET] Max alertas atingido, encerrando leitura"));
            break;
        }

        // Lê dados disponíveis
        int avail = stream->available();
        if (avail <= 0) {
            delay(10);
            continue;
        }

        // Lê no máximo 512 bytes por vez
        int toRead = (avail > 512) ? 512 : avail;
        char chunk[513];
        int bytesRead = stream->readBytes(chunk, toRead);
        if (bytesRead <= 0) continue;

        chunk[bytesRead] = '\0';
        totalBytesRead += bytesRead;
        buffer += chunk;

        // Processa <item>...</item> completos no buffer
        while (true) {
            if (!insideItem) {
                int pos = buffer.indexOf("<item>");
                if (pos < 0) {
                    // Mantém últimos 20 chars para caso "<item>" esteja split
                    if (buffer.length() > 20) {
                        buffer = buffer.substring(buffer.length() - 20);
                    }
                    break;
                }
                insideItem = true;
                // Remove tudo antes do <item>
                buffer = buffer.substring(pos);
                itemStart = 0;
            }

            // Procura </item> de fechamento
            int endPos = buffer.indexOf("</item>");
            if (endPos < 0) {
                // Item incompleto — se o buffer ficou muito grande, descarta
                if (buffer.length() > BUF_SIZE) {
                    Serial.println(F("[INMET] Item RSS muito grande, descartando"));
                    buffer = "";
                    insideItem = false;
                }
                break;
            }

            // Extrai o item completo
            String item = buffer.substring(0, endPos + 7);
            buffer = buffer.substring(endPos + 7);
            insideItem = false;

            // ── Verifica se este alerta afeta nossa mesorregião ──
            // O campo Área fica dentro de <description><![CDATA[...]]></description>
            // e contém as mesorregiões separadas por vírgula
            // Procura pelo prefixo da mesorregião da estação
            if (strlen(cfg.alertsRegion) > 0 && item.indexOf(cfg.alertsRegion) < 0) {
                // Não afeta nossa região, pula
                continue;
            }

            // ── Este alerta afeta nossa região! Extrair dados ──
            Serial.printf("[INMET] Alerta encontrado para %s!\n",
                          strlen(cfg.alertsRegion) > 0 ? cfg.alertsRegion : "Brasil (sem filtro)");

            // Extrair título: <title>Aviso de XXXX. Severidade Grau: YYYY</title>
            String evento = "";
            String severidade = "";
            int titleStart = item.indexOf("<title>");
            int titleEnd   = item.indexOf("</title>");
            if (titleStart >= 0 && titleEnd > titleStart) {
                String title = item.substring(titleStart + 7, titleEnd);
                // Formato: "Aviso de EVENTO. Severidade Grau: SEVERIDADE"
                int avisoPos = title.indexOf("Aviso de ");
                int dotPos   = title.indexOf(".");
                if (avisoPos >= 0 && dotPos > avisoPos) {
                    evento = title.substring(avisoPos + 9, dotPos);
                    evento.trim();
                }
                int sevPos = title.indexOf("Grau:");
                if (sevPos >= 0) {
                    severidade = title.substring(sevPos + 5);
                    severidade.trim();
                }
            }

            // Extrair campos da tabela HTML dentro de CDATA
            String descricao = "";
            String inicio = "";
            String fim = "";

            // Localiza o bloco CDATA
            int cdataStart = item.indexOf("<![CDATA[");
            int cdataEnd   = item.indexOf("]]>");
            if (cdataStart >= 0 && cdataEnd > cdataStart) {
                String cdata = item.substring(cdataStart + 9, cdataEnd);
                descricao = extractTdAfterTh(cdata, "Descri");  // "Descrição" com encoding
                if (descricao.length() == 0) {
                    descricao = extractTdAfterTh(cdata, "scri");  // fallback
                }
                inicio = extractTdAfterTh(cdata, "cio");  // "Início"
                if (inicio.length() == 0) {
                    inicio = extractTdAfterTh(cdata, "In");
                }
                fim = extractTdAfterTh(cdata, "Fim");
            }

            // Limpa prefixo "INMET publica aviso iniciando em: DD/MM/AAAA HH:MM. "
            int dotPosDesc = descricao.indexOf(". ");
            if (dotPosDesc >= 0 && dotPosDesc < 50) {
                descricao = descricao.substring(dotPosDesc + 2);
            }

            // Preenche o alerta
            aData.alerts[alertIdx].descricao    = evento.length() > 0 ? evento : "Alerta Meteorologico";
            aData.alerts[alertIdx].severidade   = severidade.length() > 0 ? severidade : "Alerta";
            aData.alerts[alertIdx].idSeveridade = severidadeToId(severidade);
            aData.alerts[alertIdx].cor          = severidadeToCor(aData.alerts[alertIdx].idSeveridade);
            aData.alerts[alertIdx].riscos       = descricao;  // descrição dos riscos
            aData.alerts[alertIdx].instrucoes   = "";
            // Formata datas (remove ".0" do final se presente)
            inicio.replace(".0", "");
            fim.replace(".0", "");
            aData.alerts[alertIdx].inicio = inicio;
            aData.alerts[alertIdx].fim    = fim;

            alertIdx++;
            yield();  // Alimenta watchdog
        }

        yield();  // Alimenta watchdog durante leitura longa
    }

    http.end();

    aData.count = alertIdx;
    aData.valid = true;
    aData.timestamp = millis();

    // Debug serial
    Serial.println(F("┌──────────────────────────────────────────┐"));
    Serial.println(F("│    Alertas Meteorológicos (INMET RSS)     │"));
    Serial.println(F("├──────────────────────────────────────────┤"));
    Serial.printf("│  Mesorregião: %-28s│\n",
                  strlen(cfg.alertsRegion) > 0 ? cfg.alertsRegion : "(sem filtro)");
    Serial.printf("│  Bytes lidos: %d                          │\n", totalBytesRead);
    if (aData.count == 0) {
        Serial.println(F("│  ✓ Nenhum alerta ativo na sua região     │"));
    } else {
        Serial.printf("│  ⚠ %d alerta(s) ativo(s)!                 │\n", aData.count);
        for (int i = 0; i < aData.count; i++) {
            Serial.printf("│  [%d] %s                              \n", i + 1, aData.alerts[i].descricao.c_str());
            Serial.printf("│      Severidade: %s (id=%d)\n", aData.alerts[i].severidade.c_str(), aData.alerts[i].idSeveridade);
            Serial.printf("│      Cor: %s\n", aData.alerts[i].cor.c_str());
            if (aData.alerts[i].inicio.length() > 0) {
                Serial.printf("│      De %s a %s\n", aData.alerts[i].inicio.c_str(), aData.alerts[i].fim.c_str());
            }
            if (aData.alerts[i].riscos.length() > 0) {
                Serial.printf("│      Riscos: %.60s...\n", aData.alerts[i].riscos.c_str());
            }
        }
    }
    Serial.println(F("└──────────────────────────────────────────┘"));

    return true;
}

// ════════════════════════════════════════════════════════════
//  QRA LOCATOR (Maidenhead Grid Square)
// ════════════════════════════════════════════════════════════
String calcMaidenhead(float lat, float lon) {
    // Converte lat/lon para Maidenhead Grid Locator (6 chars)
    // Ex: 51.4781, -0.0010 → IO91wm
    float lonAdj = lon + 180.0f;
    float latAdj = lat + 90.0f;

    char grid[7];
    grid[0] = 'A' + (int)(lonAdj / 20.0f);
    grid[1] = 'A' + (int)(latAdj / 10.0f);
    grid[2] = '0' + (int)(fmod(lonAdj, 20.0f) / 2.0f);
    grid[3] = '0' + (int)(fmod(latAdj, 10.0f));
    grid[4] = 'a' + (int)(fmod(lonAdj, 2.0f) / (2.0f / 24.0f));
    grid[5] = 'a' + (int)(fmod(latAdj, 1.0f) / (1.0f / 24.0f));
    grid[6] = '\0';

    return String(grid);
}

// ════════════════════════════════════════════════════════════
//  TENDÊNCIA BAROMÉTRICA
// ════════════════════════════════════════════════════════════
static float pressureHistory[PRESSURE_HISTORY_SIZE];
static int   pressureHistoryIdx = 0;
static int   pressureHistoryCount = 0;

void pressureTrendUpdate(float pressureHpa) {
    if (pressureHpa <= 0) return; // Ignora leitura inválida
    pressureHistory[pressureHistoryIdx] = pressureHpa;
    pressureHistoryIdx = (pressureHistoryIdx + 1) % PRESSURE_HISTORY_SIZE;
    if (pressureHistoryCount < PRESSURE_HISTORY_SIZE) {
        pressureHistoryCount++;
    }
}

float getPressureTrendDelta() {
    if (pressureHistoryCount < 2) return 0.0f;
    // Compara a leitura mais recente com a mais antiga no buffer
    int oldestIdx;
    if (pressureHistoryCount < PRESSURE_HISTORY_SIZE) {
        oldestIdx = 0;
    } else {
        oldestIdx = pressureHistoryIdx; // Circular: o próximo a ser sobrescrito é o mais antigo
    }
    int newestIdx = (pressureHistoryIdx - 1 + PRESSURE_HISTORY_SIZE) % PRESSURE_HISTORY_SIZE;
    return pressureHistory[newestIdx] - pressureHistory[oldestIdx];
}

int getPressureTrend() {
    float delta = getPressureTrendDelta();
    if (delta > PRESSURE_TREND_UP) return 1;    // Subindo
    if (delta < PRESSURE_TREND_DOWN) return -1;  // Descendo
    return 0; // Estável
}

String getPressureTrendArrow() {
    int trend = getPressureTrend();
    if (trend > 0) return "\xe2\x86\x91";  // ↑ UTF-8
    if (trend < 0) return "\xe2\x86\x93";  // ↓ UTF-8
    return "\xe2\x86\x92";                  // → UTF-8
}
