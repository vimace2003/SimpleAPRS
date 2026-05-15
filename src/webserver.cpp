// ============================================================
// SimpleAPRS - webserver.cpp
// WebServer com Dashboard bonito e Configuração completa
// ============================================================
#include "webserver.h"
#include "sensors.h"
#include "aprs.h"
#include "storage.h"
#include "display.h"
#include "weather.h"
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <ArduinoJson.h>
#include <LittleFS.h>

static ESP8266WebServer server(80);
static AppConfig *pCfg = nullptr;

// ── Página principal (Dashboard) ─────────────────────────────
static const char PAGE_DASHBOARD[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SimpleAPRS WX - Dashboard</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
:root{--bg:#0f172a;--card:#1e293b;--accent:#38bdf8;--accent2:#22d3ee;--green:#4ade80;--yellow:#facc15;--red:#f87171;--text:#e2e8f0;--text2:#94a3b8;--radius:16px}
body{font-family:'Segoe UI',system-ui,sans-serif;background:var(--bg);color:var(--text);min-height:100vh}
.header{background:linear-gradient(135deg,#1e3a5f,#0f172a);padding:20px;text-align:center;border-bottom:2px solid var(--accent)}
.header h1{font-size:1.5em;color:var(--accent);margin-bottom:4px}
.header p{color:var(--text2);font-size:0.85em}
.nav{display:flex;justify-content:center;gap:10px;padding:15px;background:#1a2332}
.nav a{color:var(--text2);text-decoration:none;padding:8px 18px;border-radius:8px;transition:all .2s;font-size:0.9em}
.nav a:hover,.nav a.active{background:var(--accent);color:var(--bg);font-weight:600}
.container{max-width:900px;margin:0 auto;padding:15px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(250px,1fr));gap:15px;margin-bottom:15px}
.card{background:var(--card);border-radius:var(--radius);padding:20px;position:relative;overflow:hidden;border:1px solid #334155;transition:transform .2s}
.card:hover{transform:translateY(-2px);border-color:var(--accent)}
.card-icon{font-size:2em;margin-bottom:10px}
.card-label{color:var(--text2);font-size:0.8em;text-transform:uppercase;letter-spacing:1px;margin-bottom:5px}
.card-value{font-size:2em;font-weight:700;color:var(--accent);line-height:1.1}
.card-sub{color:var(--text2);font-size:0.8em;margin-top:5px}
.card-value.green{color:var(--green)} .card-value.yellow{color:var(--yellow)} .card-value.red{color:var(--red)}
.wide{grid-column:1/-1}
.status-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:10px}
.status-item{background:#0f172a;padding:12px;border-radius:10px;text-align:center}
.status-item .label{font-size:0.75em;color:var(--text2);margin-bottom:4px}
.status-item .val{font-size:1.1em;font-weight:600}
.minmax{display:flex;justify-content:space-between;margin-top:8px;font-size:0.8em;color:var(--text2)}
.minmax span{padding:3px 8px;border-radius:6px;background:#0f172a}
.comfort-bar{height:8px;border-radius:4px;background:#334155;margin-top:10px;overflow:hidden}
.comfort-fill{height:100%;border-radius:4px;transition:width .5s}
.aprs-packet{background:#0f172a;border:1px solid #334155;border-radius:10px;padding:12px;font-family:monospace;font-size:0.8em;word-break:break-all;color:var(--accent2);margin-top:10px;max-height:80px;overflow-y:auto}
.badge{display:inline-block;padding:3px 10px;border-radius:20px;font-size:0.75em;font-weight:600}
.badge-ok{background:#065f46;color:#6ee7b7}
.badge-warn{background:#713f12;color:#fde047}
.badge-err{background:#7f1d1d;color:#fca5a5}
.footer{text-align:center;padding:15px;color:var(--text2);font-size:0.75em;border-top:1px solid #334155;margin-top:20px}
@media(max-width:500px){.card-value{font-size:1.5em}.grid{grid-template-columns:1fr}}
</style>
</head>
<body>
<div class="header">
<h1>&#x1F321;&#xFE0F; SimpleAPRS WX Station</h1>
<p id="stationName">Carregando...</p>
</div>
<div class="nav">
<a href="/" class="active">Dashboard</a>
<a href="/config">Configurações</a>
<a href="/about">Sobre</a>
</div>
<div class="container">
<div class="grid">
<div class="card">
<div class="card-icon">&#x1F321;&#xFE0F;</div>
<div class="card-label">Temperatura</div>
<div class="card-value" id="temp">--.-°C</div>
<div class="card-sub" id="tempF">--.-°F</div>
<div class="minmax"><span>&#x2B07; Min: <b id="tempMin">--.-</b>°C</span><span>&#x2B06; Max: <b id="tempMax">--.-</b>°C</span></div>
</div>
<div class="card">
<div class="card-icon">&#x1F4A7;</div>
<div class="card-label">Umidade Relativa</div>
<div class="card-value" id="humi">--.-%</div>
<div class="card-sub" id="absHumi">Abs: -- g/m³</div>
<div class="minmax"><span>&#x2B07; Min: <b id="humiMin">--.-</b>%</span><span>&#x2B06; Max: <b id="humiMax">--.-</b>%</span></div>
</div>
<div class="card">
<div class="card-icon">&#x2600;&#xFE0F;</div>
<div class="card-label">Sensação Térmica</div>
<div class="card-value" id="heatIdx">--.-°C</div>
<div class="card-sub">Heat Index</div>
</div>
<div class="card">
<div class="card-icon">&#x1F4A8;</div>
<div class="card-label">Ponto de Orvalho</div>
<div class="card-value" id="dewPt">--.-°C</div>
<div class="card-sub">Dew Point</div>
</div>
<div class="card">
<div class="card-icon">&#x1F60A;</div>
<div class="card-label">Conforto Térmico</div>
<div class="card-value green" id="comfort">Aguardando...</div>
<div class="comfort-bar"><div class="comfort-fill" id="comfortBar" style="width:0%;background:var(--green)"></div></div>
</div>
<div class="card">
<div class="card-icon">&#x1F32C;&#xFE0F;</div>
<div class="card-label">Vento</div>
<div class="card-value" id="wind">-- m/s</div>
<div class="card-sub">Dir: <span id="windDir">---</span> (<span id="windDeg">--</span>°) | Rajada: <span id="windGust">--</span> m/s</div>
</div>
<div class="card">
<div class="card-icon">&#x1F4CC;</div>
<div class="card-label">Pressão Atmosférica</div>
<div class="card-value" id="pressure">-- hPa</div>
<div class="card-sub">Tend: <span id="pressureTrend">--</span> (<span id="pressureDelta">--</span> hPa/30m) | Vis: <span id="visibility">--</span></div>
</div>
<div class="card">
<div class="card-icon">&#x2601;&#xFE0F;</div>
<div class="card-label">Condição do Tempo</div>
<div class="card-value" id="wxDesc" style="font-size:1.3em">--</div>
<div class="card-sub">Nuvens: <span id="clouds">--</span>% | Chuva 1h: <span id="rain">0</span> mm</div>
</div>
<div class="card">
<div class="card-icon">&#x1F305;</div>
<div class="card-label">Nascer / Pôr do Sol</div>
<div class="card-value" style="font-size:1.2em">&#x2600; <span id="sunrise">--:--</span> &#x1F319; <span id="sunset">--:--</span></div>
<div class="card-sub">Fonte: OpenWeatherMap</div>
</div>
<div class="card">
<div class="card-icon">&#x1F4CD;</div>
<div class="card-label">QRA Locator (Maidenhead)</div>
<div class="card-value" id="qraLocator" style="font-size:1.5em">------</div>
<div class="card-sub">Grid Square | <span id="qraCallsign">--</span></div>
</div>
<div class="card" id="alertCard">
<div class="card-icon">&#x26A0;&#xFE0F;</div>
<div class="card-label">Alertas INMET</div>
<div class="card-value green" id="alertStatus" style="font-size:1.2em">Carregando...</div>
<div class="card-sub" id="alertDetail">Fonte: API INMET (gratuita)</div>
<div class="aprs-packet" id="alertDesc" style="display:none;max-height:120px">Sem alertas</div>
</div>
<div class="card">
<div class="card-icon">&#x1F4E1;</div>
<div class="card-label">APRS-IS</div>
<div class="card-value" id="aprsStatus">--</div>
<div class="card-sub">Pacotes TX: <span id="aprsTx">0</span> | Último: <span id="aprsLast">Nunca</span></div>
<div class="aprs-packet" id="aprsPacket">Nenhum pacote enviado</div>
</div>
<div class="card wide">
<div class="card-icon">&#x1F4CA;</div>
<div class="card-label">Status do Sistema</div>
<div class="status-grid">
<div class="status-item"><div class="label">WiFi</div><div class="val" id="wifiStatus">--</div></div>
<div class="status-item"><div class="label">SSID</div><div class="val" id="wifiSSID" style="font-size:0.9em">--</div></div>
<div class="status-item"><div class="label">RSSI</div><div class="val" id="rssi">-- dBm</div></div>
<div class="status-item"><div class="label">Canal WiFi</div><div class="val" id="wifiCh">--</div></div>
<div class="status-item"><div class="label">IP Local</div><div class="val" id="ip" style="font-size:0.9em">--.--.--.--</div></div>
<div class="status-item"><div class="label">Gateway</div><div class="val" id="gateway" style="font-size:0.9em">--</div></div>
<div class="status-item"><div class="label">Subnet</div><div class="val" id="subnet" style="font-size:0.9em">--</div></div>
<div class="status-item"><div class="label">DNS</div><div class="val" id="dns" style="font-size:0.9em">--</div></div>
<div class="status-item"><div class="label">MAC</div><div class="val" id="mac" style="font-size:0.75em">--</div></div>
<div class="status-item"><div class="label">BSSID (AP)</div><div class="val" id="bssid" style="font-size:0.75em">--</div></div>
<div class="status-item"><div class="label">Hostname</div><div class="val" id="hostname" style="font-size:0.85em">--</div></div>
<div class="status-item"><div class="label">Uptime</div><div class="val" id="uptime">--</div></div>
<div class="status-item"><div class="label">Free Heap</div><div class="val" id="heap">-- KB</div></div>
<div class="status-item"><div class="label">Heap Fragmentação</div><div class="val" id="heapFrag">--%</div></div>
<div class="status-item"><div class="label">Maior Bloco Livre</div><div class="val" id="heapMaxBlock">-- KB</div></div>
<div class="status-item"><div class="label">CPU</div><div class="val" id="cpuFreq">-- MHz</div></div>
<div class="status-item"><div class="label">Flash Size</div><div class="val" id="flashSize">-- KB</div></div>
<div class="status-item"><div class="label">Flash Speed</div><div class="val" id="flashSpeed">-- MHz</div></div>
<div class="status-item"><div class="label">Sketch Usado</div><div class="val" id="sketchSize">-- KB</div></div>
<div class="status-item"><div class="label">Sketch Livre</div><div class="val" id="sketchFree">-- KB</div></div>
<div class="status-item"><div class="label">FS Usado/Total</div><div class="val" id="fsUsage" style="font-size:0.85em">-- / -- KB</div></div>
<div class="status-item"><div class="label">Chip ID</div><div class="val" id="chipId" style="font-size:0.85em">--</div></div>
<div class="status-item"><div class="label">Flash Chip ID</div><div class="val" id="flashChipId" style="font-size:0.85em">--</div></div>
<div class="status-item"><div class="label">SDK</div><div class="val" id="sdk" style="font-size:0.85em">--</div></div>
<div class="status-item"><div class="label">Core Arduino</div><div class="val" id="coreVer" style="font-size:0.85em">--</div></div>
<div class="status-item"><div class="label">Motivo Reset</div><div class="val" id="resetReason" style="font-size:0.75em">--</div></div>
<div class="status-item"><div class="label">VCC</div><div class="val" id="vcc">-- V</div></div>
<div class="status-item"><div class="label">mDNS</div><div class="val" id="mdns" style="font-size:0.8em">--</div></div>
<div class="status-item"><div class="label">OTA</div><div class="val" id="ota">--</div></div>
<div class="status-item"><div class="label">Versão FW</div><div class="val" id="version">--</div></div>
</div>
</div>
</div>
</div>
<div class="footer">SimpleAPRS v<span id="footVer">1.0.0</span> | <span id="footCall">--</span> | ESP8266 | 73!</div>
<script>
function fmt(v,d){return v!==null&&v!==undefined?Number(v).toFixed(d):'--';}
function uptimeStr(ms){
  let s=Math.floor(ms/1000),m=Math.floor(s/60),h=Math.floor(m/60),d=Math.floor(h/24);
  s%=60;m%=60;h%=24;
  return(d>0?d+'d ':'')+(h>0?h+'h ':'')+(m>0?m+'m ':'')+(s+'s');
}
function comfortColor(c){
  if(!c)return{color:'var(--text2)',pct:0};
  c=c.toLowerCase();
  if(c.includes('vida')||c.includes('extremo'))return{color:'var(--red)',pct:100};
  if(c.includes('perigo')||c.includes('quente'))return{color:'#f97316',pct:80};
  if(c.includes('atencao')||c.includes('calor'))return{color:'var(--yellow)',pct:60};
  if(c.includes('confort'))return{color:'var(--green)',pct:45};
  if(c.includes('agrad'))return{color:'var(--accent2)',pct:35};
  if(c.includes('fresco'))return{color:'var(--accent)',pct:25};
  if(c.includes('frio'))return{color:'#818cf8',pct:15};
  if(c.includes('muito frio'))return{color:'#c084fc',pct:10};
  return{color:'var(--text2)',pct:50};
}
function update(){
  fetch('/api/data').then(r=>r.json()).then(d=>{
    document.getElementById('stationName').textContent=d.stationName||'SimpleAPRS WX';
    document.getElementById('temp').textContent=fmt(d.temperature,1)+'°C';
    document.getElementById('tempF').textContent=fmt(d.tempFahrenheit,1)+'°F';
    document.getElementById('humi').textContent=fmt(d.humidity,1)+'%';
    document.getElementById('absHumi').textContent='Abs: '+fmt(d.absHumidity,2)+' g/m³';
    document.getElementById('heatIdx').textContent=fmt(d.heatIndex,1)+'°C';
    document.getElementById('dewPt').textContent=fmt(d.dewPoint,1)+'°C';
    document.getElementById('comfort').textContent=d.comfortLevel||'--';
    let cc=comfortColor(d.comfortLevel);
    document.getElementById('comfort').style.color=cc.color;
    let bar=document.getElementById('comfortBar');
    bar.style.width=cc.pct+'%';bar.style.background=cc.color;
    document.getElementById('tempMin').textContent=fmt(d.tempMin,1);
    document.getElementById('tempMax').textContent=fmt(d.tempMax,1);
    document.getElementById('humiMin').textContent=fmt(d.humiMin,1);
    document.getElementById('humiMax').textContent=fmt(d.humiMax,1);
    document.getElementById('aprsStatus').textContent=d.aprsStatus||'--';
    document.getElementById('aprsTx').textContent=d.aprsSendCount||0;
    let lt=d.aprsLastSendTime;
    document.getElementById('aprsLast').textContent=lt>0?uptimeStr(d.uptime-lt/1)+' atrás':'Nunca';
    document.getElementById('aprsPacket').textContent=d.aprsLastPacket||'Nenhum pacote';
    // OpenWeather
    // Mostra vento local se disponível, senão OWM
    if(d.windSpeedLocal && d.windSpeedLocal > 0.01) {
      var kmh = d.windSpeedLocal * 3.6;
      document.getElementById('wind').textContent = fmt(kmh,1)+' km/h (local)';
    } else if(d.owmValid) {
      document.getElementById('wind').textContent = fmt(d.windSpeed,1)+' m/s (OWM)';
    } else {
      document.getElementById('wind').textContent = '-- km/h';
    }
    document.getElementById('windDir').textContent=d.windDirStr||'---';
    document.getElementById('windDeg').textContent=d.windDeg>=0?d.windDeg:'--';
    document.getElementById('windGust').textContent=d.owmValid?fmt(d.windGust,1):'--';
    document.getElementById('pressure').textContent=d.owmValid?fmt(d.pressure,0)+' hPa':'-- hPa';
    document.getElementById('pressureTrend').textContent=d.pressureTrendArrow||'--';
    document.getElementById('pressureDelta').textContent=d.pressureDelta!==undefined?fmt(d.pressureDelta,1):'--';
    let vis=d.visibility;document.getElementById('visibility').textContent=vis>=1000?(vis/1000).toFixed(1)+' km':vis+' m';
    document.getElementById('wxDesc').textContent=d.wxDescription||'--';
    document.getElementById('clouds').textContent=d.clouds!==undefined?d.clouds:'--';
    document.getElementById('rain').textContent=d.owmValid?fmt(d.rain1h,1):'0';
    if(d.sunrise){let sr=new Date(d.sunrise*1000);document.getElementById('sunrise').textContent=sr.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'});}
    if(d.sunset){let ss=new Date(d.sunset*1000);document.getElementById('sunset').textContent=ss.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'});}
    document.getElementById('qraLocator').textContent=d.qraLocator||'------';    // Alertas INMET
    let ac=document.getElementById('alertCard');
    let as2=document.getElementById('alertStatus');
    let ad=document.getElementById('alertDetail');
    let adesc=document.getElementById('alertDesc');
    if(d.alertCount>0){
      as2.textContent=d.alertCount+' Alerta(s)!';as2.className='card-value red';
      ac.style.borderColor='var(--red)';
      let det='';for(let i=0;i<d.alerts.length;i++){det+=(i+1)+'. '+d.alerts[i].descricao+' ('+d.alerts[i].severidade+') ';}
      ad.textContent=det;
      adesc.style.display='block';adesc.textContent=d.alerts[0].riscos||'Sem detalhes';
    }else if(d.alertsValid){
      as2.textContent='Sem alertas';as2.className='card-value green';
      ac.style.borderColor='#334155';ad.textContent='Nenhum alerta ativo na regiao';adesc.style.display='none';
    }else{
      as2.textContent='Indisponivel';as2.className='card-value';
      ad.textContent='API INMET indisponivel';adesc.style.display='none';
    }
    document.getElementById('wifiStatus').innerHTML=d.wifiConnected?'<span class="badge badge-ok">Conectado</span>':'<span class="badge badge-err">Desconectado</span>';
    document.getElementById('wifiSSID').textContent=d.wifiSSID||'--';
    document.getElementById('rssi').textContent=(d.rssi||'--')+' dBm';
    document.getElementById('wifiCh').textContent=d.wifiChannel||'--';
    document.getElementById('ip').textContent=d.ip||'--';
    document.getElementById('gateway').textContent=d.gateway||'--';
    document.getElementById('subnet').textContent=d.subnet||'--';
    document.getElementById('dns').textContent=d.dns||'--';
    document.getElementById('mac').textContent=d.mac||'--';
    document.getElementById('bssid').textContent=d.bssid||'--';
    document.getElementById('hostname').textContent=d.hostname||'--';
    document.getElementById('uptime').textContent=uptimeStr(d.uptime);
    document.getElementById('heap').textContent=fmt(d.freeHeap/1024,1)+' KB';
    document.getElementById('heapFrag').textContent=(d.heapFrag!==undefined?d.heapFrag:'--')+'%';
    document.getElementById('heapMaxBlock').textContent=d.heapMaxBlock?fmt(d.heapMaxBlock/1024,1)+' KB':'--';
    document.getElementById('cpuFreq').textContent=(d.cpuFreq||'--')+' MHz';
    document.getElementById('flashSize').textContent=d.flashSize?fmt(d.flashSize/1024,0)+' KB':'--';
    document.getElementById('flashSpeed').textContent=d.flashSpeed?fmt(d.flashSpeed/1000000,0)+' MHz':'--';
    document.getElementById('sketchSize').textContent=d.sketchSize?fmt(d.sketchSize/1024,1)+' KB':'--';
    document.getElementById('sketchFree').textContent=d.sketchFree?fmt(d.sketchFree/1024,1)+' KB':'--';
    document.getElementById('fsUsage').textContent=(d.fsUsed!==undefined&&d.fsTotal?fmt(d.fsUsed/1024,1)+' / '+fmt(d.fsTotal/1024,1)+' KB':'--');
    document.getElementById('chipId').textContent=d.chipId||'--';
    document.getElementById('flashChipId').textContent=d.flashChipId||'--';
    document.getElementById('sdk').textContent=d.sdkVersion||'--';
    document.getElementById('coreVer').textContent=d.coreVersion||'--';
    document.getElementById('resetReason').textContent=d.resetReason||'--';
    document.getElementById('vcc').textContent=d.vcc?fmt(d.vcc/1000.0,2)+' V':'N/D';
    document.getElementById('mdns').textContent=d.mdns||'--';
    document.getElementById('ota').textContent=d.otaEnabled?'Habilitado':'--';
    document.getElementById('version').textContent=d.version||'--';
    document.getElementById('footVer').textContent=d.version||'1.0.0';
    document.getElementById('footCall').textContent=d.aprsCallsign||'--';
    document.getElementById('qraCallsign').textContent=d.aprsCallsign||'--';
    // Color da temp
    let tv=d.temperature;
    let te=document.getElementById('temp');
    if(tv!==null){
      if(tv<10)te.className='card-value';
      else if(tv<30)te.className='card-value green';
      else if(tv<35)te.className='card-value yellow';
      else te.className='card-value red';
    }
  }).catch(e=>console.error('Erro:',e));
}
update();setInterval(update,5000);
</script>
</body>
</html>
)rawliteral";

// ── Página de Configuração ──────────────────────────────────
static const char PAGE_CONFIG[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SimpleAPRS WX - Configurações</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
:root{--bg:#0f172a;--card:#1e293b;--accent:#38bdf8;--accent2:#22d3ee;--green:#4ade80;--yellow:#facc15;--red:#f87171;--text:#e2e8f0;--text2:#94a3b8;--radius:16px}
body{font-family:'Segoe UI',system-ui,sans-serif;background:var(--bg);color:var(--text);min-height:100vh}
.header{background:linear-gradient(135deg,#1e3a5f,#0f172a);padding:20px;text-align:center;border-bottom:2px solid var(--accent)}
.header h1{font-size:1.5em;color:var(--accent)}
.header p{color:var(--text2);font-size:0.85em}
.nav{display:flex;justify-content:center;gap:10px;padding:15px;background:#1a2332}
.nav a{color:var(--text2);text-decoration:none;padding:8px 18px;border-radius:8px;transition:all .2s;font-size:0.9em}
.nav a:hover,.nav a.active{background:var(--accent);color:var(--bg);font-weight:600}
.container{max-width:700px;margin:0 auto;padding:15px}
.section{background:var(--card);border-radius:var(--radius);padding:20px;margin-bottom:15px;border:1px solid #334155}
.section h2{font-size:1.1em;color:var(--accent);margin-bottom:15px;padding-bottom:8px;border-bottom:1px solid #334155}
.field{margin-bottom:14px}
.field label{display:block;font-size:0.85em;color:var(--text2);margin-bottom:5px;font-weight:500}
.field input,.field select{width:100%;padding:10px 12px;background:#0f172a;border:1px solid #334155;border-radius:8px;color:var(--text);font-size:0.95em;transition:border .2s}
.field input:focus,.field select:focus{outline:none;border-color:var(--accent)}
.field input[type=checkbox]{width:auto;margin-right:8px}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.btn{padding:12px 24px;border:none;border-radius:10px;font-size:1em;font-weight:600;cursor:pointer;transition:all .2s}
.btn-primary{background:var(--accent);color:var(--bg)}
.btn-primary:hover{background:var(--accent2)}
.btn-danger{background:var(--red);color:#fff}
.btn-danger:hover{background:#ef4444}
.btn-secondary{background:#334155;color:var(--text)}
.btn-secondary:hover{background:#475569}
.actions{display:flex;gap:10px;justify-content:flex-end;margin-top:20px;flex-wrap:wrap}
.toast{position:fixed;bottom:20px;right:20px;padding:14px 24px;border-radius:10px;color:#fff;font-weight:600;display:none;z-index:999;animation:fadeIn .3s}
.toast.ok{background:#065f46;display:block}
.toast.err{background:#7f1d1d;display:block}
@keyframes fadeIn{from{opacity:0;transform:translateY(10px)}to{opacity:1;transform:translateY(0)}}
.check-row{display:flex;align-items:center;gap:8px}
.footer{text-align:center;padding:15px;color:var(--text2);font-size:0.75em;border-top:1px solid #334155;margin-top:20px}
</style>
</head>
<body>
<div class="header">
<h1>&#x2699;&#xFE0F; Configurações</h1>
<p>SimpleAPRS WX Station</p>
</div>
<div class="nav">
<a href="/">Dashboard</a>
<a href="/config" class="active">Configurações</a>
<a href="/about">Sobre</a>
</div>
<div class="container">
<form id="cfgForm">
<div class="section">
<h2>&#x1F4E1; APRS-IS</h2>
<div class="row">
<div class="field"><label>Indicativo</label><input id="aprsCallsign" maxlength="9"></div>
<div class="field"><label>SSID</label><input id="aprsSsid" type="number" min="0" max="15"></div>
</div>
<div class="row">
<div class="field"><label>Servidor APRS</label><input id="aprsServer" maxlength="63"></div>
<div class="field"><label>Porta</label><input id="aprsPort" type="number"></div>
</div>
<div class="row">
<div class="field"><label>Latitude</label><input id="aprsLat" type="number" step="0.0001"></div>
<div class="field"><label>Longitude</label><input id="aprsLon" type="number" step="0.0001"></div>
</div>
<div class="field"><label>Altitude (metros)</label><input id="aprsAltitude" type="number" min="0" max="9999"></div>
<div class="field"><label>Comentário APRS</label><input id="aprsComment" maxlength="63"></div>
<div class="row">
<div class="field"><label>Intervalo de Envio (segundos)</label><input id="aprsSendInterval" type="number" min="60" max="3600"></div>
<div class="field check-row" style="align-self:end;padding-bottom:2px"><input type="checkbox" id="aprsEnabled"><label for="aprsEnabled" style="margin:0">APRS Habilitado</label></div>
</div>
</div>
<div class="section">
<h2>&#x1F4F6; WiFi</h2>
<p style="font-size:0.8em;color:var(--text2);margin-bottom:12px">Tenta a rede prim&aacute;ria primeiro. Se n&atilde;o conectar, usa a secund&aacute;ria.</p>
<div class="row">
<div class="field"><label>SSID Prim&aacute;rio</label><input id="wifiSSID" maxlength="32"></div>
<div class="field"><label>Senha Prim&aacute;ria</label><input id="wifiPassword" type="password" maxlength="64"></div>
</div>
<div class="row">
<div class="field"><label>SSID Secund&aacute;rio</label><input id="wifi2SSID" maxlength="32"></div>
<div class="field"><label>Senha Secund&aacute;ria</label><input id="wifi2Password" type="password" maxlength="64"></div>
</div>
</div>
<div class="section">
<h2>&#x1F6A8; Alertas</h2>
<div class="row">
<div class="field"><label>Temp. Alta (°C)</label><input id="tempAlertHigh" type="number" step="0.5"></div>
<div class="field"><label>Temp. Baixa (°C)</label><input id="tempAlertLow" type="number" step="0.5"></div>
</div>
<div class="row">
<div class="field"><label>Umidade Alta (%)</label><input id="humiAlertHigh" type="number" step="1"></div>
<div class="field"><label>Umidade Baixa (%)</label><input id="humiAlertLow" type="number" step="1"></div>
</div>
<div class="check-row"><input type="checkbox" id="buzzerEnabled"><label for="buzzerEnabled">Buzzer Habilitado</label></div>
</div>
<div class="section">
<h2>&#x2601;&#xFE0F; OpenWeatherMap</h2>
<p style="font-size:0.8em;color:var(--text2);margin-bottom:12px">Dados de vento, press&atilde;o, nuvens e previs&atilde;o. Necess&aacute;ria API key gratuita.</p>
<div class="field"><label>API Key</label><input id="owmApiKey" maxlength="47"></div>
<div class="row">
<div class="field"><label>Intervalo de Consulta (segundos)</label><input id="owmInterval" type="number" min="60" max="3600"></div>
<div class="field check-row" style="align-self:end;padding-bottom:2px"><input type="checkbox" id="owmEnabled"><label for="owmEnabled" style="margin:0">OpenWeather Habilitado</label></div>
</div>
<p style="font-size:0.8em;color:var(--text2);margin:12px 0 8px 0">&#x26A0;&#xFE0F; <b>Alertas INMET</b> - API p&uacute;blica e gratuita do Instituto Nacional de Meteorologia</p>
<div class="field"><label>Mesorregi&atilde;o (filtro, ex: "Grande Florian", vazio = todos)</label><input id="alertsRegion" maxlength="31"></div>
<div class="row">
<div class="field"><label>Intervalo Alertas (segundos)</label><input id="alertsInterval" type="number" min="300" max="7200"></div>
<div class="field check-row" style="align-self:end;padding-bottom:2px"><input type="checkbox" id="alertsEnabled"><label for="alertsEnabled" style="margin:0">Alertas INMET Habilitado</label></div>
</div>
</div>
<div class="section">
<h2>&#x1F4FA; Display &amp; Geral</h2>
<div class="row">
<div class="field"><label>Nome da Estação</label><input id="stationName" maxlength="31"></div>
<div class="field"><label>Fuso Horário (UTC offset)</label><input id="utcOffset" type="number" min="-12" max="14"></div>
</div>
<div class="row">
<div class="field"><label>Rotação LCD (segundos)</label><input id="lcdRotateInterval" type="number" min="2" max="60"></div>
<div class="field check-row" style="align-self:end;padding-bottom:2px"><input type="checkbox" id="lcdBacklight"><label for="lcdBacklight" style="margin:0">Backlight LCD</label></div>
</div>
</div>
<div class="section">
<h2>&#x1F4CD; Beacons Extras de Posição</h2>
<p style="font-size:0.8em;color:var(--text2);margin-bottom:12px">Beacons de posição APRS adicionais enviados junto com o pacote WX. Máximo: 3 beacons. Comentário máximo: 128 caracteres ASCII.</p>
<div id="beaconsContainer"></div>
<button type="button" class="btn btn-secondary" onclick="addBeacon()" id="btnAddBeacon" style="margin-top:10px">&#x2795; Adicionar Beacon</button>
</div>
<div class="actions">
<button type="button" class="btn btn-danger" onclick="resetCfg()">Resetar Padrão</button>
<button type="button" class="btn btn-secondary" onclick="resetMinMax()">Resetar Min/Max</button>
<button type="button" class="btn btn-secondary" onclick="reboot()">Reiniciar ESP</button>
<button type="submit" class="btn btn-primary">Salvar Configurações</button>
</div>
</form>
</div>
<div id="toast" class="toast"></div>
<div class="footer">SimpleAPRS v1.0.0 | 73!</div>
<script>
const fields=['aprsCallsign','aprsSsid','aprsServer','aprsPort','aprsLat','aprsLon','aprsAltitude','aprsComment',
'aprsSendInterval','aprsEnabled','wifiSSID','wifiPassword','wifi2SSID','wifi2Password','tempAlertHigh','tempAlertLow',
'humiAlertHigh','humiAlertLow','buzzerEnabled','owmApiKey','owmInterval','owmEnabled','alertsEnabled','alertsInterval','alertsRegion','stationName','utcOffset','lcdRotateInterval','lcdBacklight'];
const checks=['aprsEnabled','buzzerEnabled','owmEnabled','alertsEnabled','lcdBacklight'];
let beacons=[];
const MAX_BEACONS=3;
const MAX_COMMENT=128;
function toast(msg,ok){
  let t=document.getElementById('toast');
  t.textContent=msg;t.className='toast '+(ok?'ok':'err');
  setTimeout(()=>{t.className='toast'},3000);
}
function renderBeacons(){
  let c=document.getElementById('beaconsContainer');
  c.innerHTML='';
  beacons.forEach((b,i)=>{
    let cmtLen=b.comment?b.comment.length:0;
    let cmtColor=cmtLen>MAX_COMMENT?'var(--red)':'var(--text2)';
    let cmtWarn=cmtLen>MAX_COMMENT?' &#x26A0; Excede '+MAX_COMMENT+' chars!':'';
    c.innerHTML+=`
    <div style="background:#0f172a;border-radius:12px;padding:15px;margin-bottom:10px;border:1px solid ${b.enabled?'var(--accent)':'#334155'}">
      <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:10px">
        <div class="check-row"><input type="checkbox" id="bcn_en_${i}" ${b.enabled?'checked':''} onchange="beacons[${i}].enabled=this.checked;renderBeacons()"><label for="bcn_en_${i}" style="margin:0;font-weight:600;color:var(--accent)">Beacon #${i+1}: ${b.callsign||'Novo'}</label></div>
        <button type="button" style="background:var(--red);color:#fff;border:none;border-radius:6px;padding:4px 10px;cursor:pointer;font-size:0.8em" onclick="removeBeacon(${i})">&#x1F5D1; Remover</button>
      </div>
      <div class="row">
        <div class="field"><label>Indicativo</label><input value="${b.callsign||''}" maxlength="9" onchange="beacons[${i}].callsign=this.value"></div>
        <div class="field"><label>SSID (-1 = sem)</label><input type="number" min="-1" max="15" value="${b.ssid!==undefined?b.ssid:-1}" onchange="beacons[${i}].ssid=parseInt(this.value)"></div>
      </div>
      <div class="row">
        <div class="field"><label>Latitude</label><input type="number" step="0.0001" value="${b.lat||0}" onchange="beacons[${i}].lat=parseFloat(this.value)"></div>
        <div class="field"><label>Longitude</label><input type="number" step="0.0001" value="${b.lon||0}" onchange="beacons[${i}].lon=parseFloat(this.value)"></div>
      </div>
      <div class="row">
        <div class="field"><label>Altitude (m)</label><input type="number" min="0" max="9999" value="${b.altitude||0}" onchange="beacons[${i}].altitude=parseInt(this.value)"></div>
        <div class="field"><label>Tabela Símbolo</label>
          <select onchange="beacons[${i}].symbolTable=this.value">
            <option value="/" ${b.symbolTable==='/'?'selected':''}>/ (Prim&aacute;ria)</option>
            <option value="&#92;" ${b.symbolTable===String.fromCharCode(92)?'selected':''}>\\ (Secund&aacute;ria)</option>
          </select>
        </div>
      </div>
      <div class="field"><label>Caractere do Ícone (ex: y = House w/ Yagi, - = House, # = Digi)</label><input maxlength="1" value="${b.symbolChar||'y'}" style="width:50px;text-align:center" onchange="beacons[${i}].symbolChar=this.value"></div>
      <div class="field"><label>Comentário <span style="color:${cmtColor};font-size:0.85em">(${cmtLen}/${MAX_COMMENT})${cmtWarn}</span></label>
        <input value="${b.comment||''}" maxlength="200" onchange="beacons[${i}].comment=this.value;renderBeacons()" oninput="beacons[${i}].comment=this.value;let l=this.value.length;this.parentElement.querySelector('span').innerHTML='('+l+'/${MAX_COMMENT})'+(l>${MAX_COMMENT}?' &#x26A0; Excede ${MAX_COMMENT} chars!':'');this.parentElement.querySelector('span').style.color=l>${MAX_COMMENT}?'var(--red)':'var(--text2)'">
      </div>
    </div>`;
  });
  document.getElementById('btnAddBeacon').style.display=beacons.length>=MAX_BEACONS?'none':'inline-block';
}
function addBeacon(){
  if(beacons.length>=MAX_BEACONS){toast('Máximo de '+MAX_BEACONS+' beacons!',false);return;}
  beacons.push({enabled:true,callsign:'',ssid:-1,lat:0,lon:0,altitude:0,symbolTable:'/',symbolChar:'y',comment:''});
  renderBeacons();
}
function removeBeacon(i){
  if(confirm('Remover beacon #'+(i+1)+' ('+beacons[i].callsign+')?')){
    beacons.splice(i,1);
    renderBeacons();
  }
}
function load(){
  fetch('/api/config').then(r=>r.json()).then(d=>{
    fields.forEach(f=>{
      let el=document.getElementById(f);
      if(!el)return;
      if(checks.includes(f))el.checked=!!d[f];
      else el.value=d[f]!==undefined?d[f]:'';
    });
    beacons=d.beacons||[];
    renderBeacons();
  }).catch(()=>toast('Erro ao carregar',false));
}
document.getElementById('cfgForm').onsubmit=function(e){
  e.preventDefault();
  // Valida comentários dos beacons
  for(let i=0;i<beacons.length;i++){
    if(beacons[i].comment&&beacons[i].comment.length>MAX_COMMENT){
      toast('Beacon #'+(i+1)+': comentário excede '+MAX_COMMENT+' caracteres! ('+beacons[i].comment.length+' chars)',false);
      return;
    }
    if(beacons[i].enabled&&(!beacons[i].callsign||beacons[i].callsign.trim()==='')){
      toast('Beacon #'+(i+1)+': indicativo é obrigatório!',false);
      return;
    }
  }
  let data={};
  fields.forEach(f=>{
    let el=document.getElementById(f);
    if(!el)return;
    if(checks.includes(f))data[f]=el.checked;
    else if(el.type==='number')data[f]=parseFloat(el.value);
    else data[f]=el.value;
  });
  data.beacons=beacons;
  data.beaconCount=beacons.length;
  fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)})
  .then(r=>r.json()).then(d=>{toast(d.message||'Salvo!',d.success!==false)}).catch(()=>toast('Erro!',false));
};
function resetCfg(){if(confirm('Resetar para configurações padrão?'))fetch('/api/reset',{method:'POST'}).then(r=>r.json()).then(d=>{toast(d.message,true);load();}).catch(()=>toast('Erro',false));}
function resetMinMax(){fetch('/api/resetminmax',{method:'POST'}).then(r=>r.json()).then(d=>toast(d.message,true)).catch(()=>toast('Erro',false));}
function reboot(){if(confirm('Reiniciar o ESP8266?'))fetch('/api/reboot',{method:'POST'}).then(()=>toast('Reiniciando...',true)).catch(()=>toast('Erro',false));}
load();
</script>
</body>
</html>
)rawliteral";

// ── API: dados dos sensores e status ─────────────────────────
static void handleApiData() {
    SensorData &d = getSensorData();
    WeatherData &w = getWeatherData();
    JsonDocument doc;

    doc["stationName"]      = pCfg->stationName;
    doc["temperature"]      = d.valid ? d.temperature : (float)NAN;
    doc["humidity"]         = d.valid ? d.humidity : (float)NAN;
    doc["heatIndex"]        = d.valid ? d.heatIndex : (float)NAN;
    doc["dewPoint"]         = d.valid ? d.dewPoint : (float)NAN;
    doc["tempFahrenheit"]   = d.valid ? d.tempFahrenheit : (float)NAN;
    doc["absHumidity"]      = d.valid ? d.absHumidity : (float)NAN;
    doc["comfortLevel"]     = d.valid ? d.comfortLevel : "Aguardando";
    doc["valid"]            = d.valid;
    doc["tempMin"]          = (d.tempMin < 900) ? d.tempMin : (float)NAN;
    doc["tempMax"]          = (d.tempMax > -900) ? d.tempMax : (float)NAN;
    doc["humiMin"]          = (d.humiMin < 900) ? d.humiMin : (float)NAN;
    doc["humiMax"]          = (d.humiMax > -900) ? d.humiMax : (float)NAN;

    // OpenWeather
  doc["owmValid"]         = w.valid;
  doc["windSpeed"]        = w.windSpeed;
  doc["windSpeedLocal"]   = d.windSpeed;
  doc["windGust"]         = w.windGust;
  doc["windDeg"]          = w.windDeg;
  doc["windDirStr"]       = weatherWindDirection(w.windDeg);
    doc["pressure"]         = w.pressure;
    doc["clouds"]           = w.clouds;
    doc["visibility"]       = w.visibility;
    doc["rain1h"]           = w.rain1h;
    doc["wxDescription"]    = w.valid ? weatherDescriptionPT(w.weatherId) : "Aguardando";
    doc["wxIcon"]           = w.icon;
    doc["sunrise"]          = w.sunrise;
    doc["sunset"]           = w.sunset;
    doc["owmTemp"]          = w.owmTemp;
    doc["owmFeelsLike"]     = w.owmFeelsLike;

    // Alertas INMET
    AlertData &a = getAlertData();
    doc["alertsValid"]      = a.valid;
    doc["alertCount"]       = a.count;
    JsonArray alertsArr = doc["alerts"].to<JsonArray>();
    for (int i = 0; i < a.count && i < MAX_ALERTS; i++) {
        JsonObject al = alertsArr.add<JsonObject>();
        al["descricao"]    = a.alerts[i].descricao;
        al["severidade"]   = a.alerts[i].severidade;
        al["riscos"]       = a.alerts[i].riscos.substring(0, 300);
        al["instrucoes"]   = a.alerts[i].instrucoes.substring(0, 300);
        al["cor"]          = a.alerts[i].cor;
        al["inicio"]       = a.alerts[i].inicio;
        al["fim"]          = a.alerts[i].fim;
        al["idSeveridade"] = a.alerts[i].idSeveridade;
    }

    doc["aprsStatus"]       = aprsGetStatus();
    doc["aprsLastPacket"]   = aprsGetLastPacket();
    doc["aprsLastSendTime"] = aprsGetLastSendTime();
    doc["aprsSendCount"]    = aprsGetSendCount();
    doc["aprsConnected"]    = aprsIsConnected();

    doc["wifiConnected"]    = (WiFi.status() == WL_CONNECTED);
    doc["wifiSSID"]         = WiFi.SSID();
    doc["rssi"]             = WiFi.RSSI();
    doc["wifiChannel"]      = WiFi.channel();
    doc["ip"]               = WiFi.localIP().toString();
    doc["gateway"]          = WiFi.gatewayIP().toString();
    doc["subnet"]           = WiFi.subnetMask().toString();
    doc["dns"]              = WiFi.dnsIP().toString();
    doc["mac"]              = WiFi.macAddress();
    doc["bssid"]            = WiFi.BSSIDstr();
    doc["hostname"]         = WiFi.hostname();
    doc["uptime"]           = millis();
    doc["freeHeap"]         = ESP.getFreeHeap();
    doc["heapFrag"]         = ESP.getHeapFragmentation();
    doc["heapMaxBlock"]     = ESP.getMaxFreeBlockSize();
    doc["cpuFreq"]          = ESP.getCpuFreqMHz();
    doc["flashSize"]        = ESP.getFlashChipSize();
    doc["flashSpeed"]       = ESP.getFlashChipSpeed();
    doc["sketchSize"]       = ESP.getSketchSize();
    doc["sketchFree"]       = ESP.getFreeSketchSpace();

    // LittleFS usage
    FSInfo fsInfo;
    if (LittleFS.info(fsInfo)) {
        doc["fsTotal"]      = fsInfo.totalBytes;
        doc["fsUsed"]       = fsInfo.usedBytes;
    } else {
        doc["fsTotal"]      = 0;
        doc["fsUsed"]       = 0;
    }

    // Chip IDs
    char chipIdHex[12];
    snprintf(chipIdHex, sizeof(chipIdHex), "0x%06X", ESP.getChipId());
    doc["chipId"]           = chipIdHex;
    char flashIdHex[12];
    snprintf(flashIdHex, sizeof(flashIdHex), "0x%06X", ESP.getFlashChipId());
    doc["flashChipId"]      = flashIdHex;

    doc["sdkVersion"]       = ESP.getSdkVersion();
    doc["coreVersion"]      = ESP.getCoreVersion();
    doc["resetReason"]      = ESP.getResetReason();
    doc["vcc"]              = ESP.getVcc();
    doc["mdns"]             = "simpleaprs.local";
    doc["otaEnabled"]       = true;
    doc["qraLocator"]       = calcMaidenhead(pCfg->aprsLat, pCfg->aprsLon);
    doc["pressureTrend"]    = getPressureTrend();
    doc["pressureTrendArrow"] = getPressureTrendArrow();
    doc["pressureDelta"]    = getPressureTrendDelta();
    doc["aprsCallsign"]     = String(pCfg->aprsCallsign) + "-" + String(pCfg->aprsSsid);
    doc["aprsLat"]          = pCfg->aprsLat;
    doc["aprsLon"]          = pCfg->aprsLon;
    doc["aprsAltitude"]     = pCfg->aprsAltitude;
    doc["version"]          = VERSION;

    String json;
    serializeJson(doc, json);
    server.send(200, "application/json", json);
}

// ── API: GET configuração ────────────────────────────────────
static void handleApiConfigGet() {
    JsonDocument doc;

    doc["wifiSSID"]          = pCfg->wifiSSID;
    doc["wifiPassword"]      = pCfg->wifiPassword;
    doc["wifi2SSID"]         = pCfg->wifi2SSID;
    doc["wifi2Password"]     = pCfg->wifi2Password;
    doc["aprsCallsign"]      = pCfg->aprsCallsign;
    doc["aprsSsid"]          = pCfg->aprsSsid;
    doc["aprsServer"]        = pCfg->aprsServer;
    doc["aprsPort"]          = pCfg->aprsPort;
    doc["aprsComment"]       = pCfg->aprsComment;
    doc["aprsLat"]           = pCfg->aprsLat;
    doc["aprsLon"]           = pCfg->aprsLon;
    doc["aprsAltitude"]      = pCfg->aprsAltitude;
    doc["aprsSendInterval"]  = pCfg->aprsSendInterval;
    doc["aprsEnabled"]       = pCfg->aprsEnabled;
    doc["tempAlertHigh"]     = pCfg->tempAlertHigh;
    doc["tempAlertLow"]      = pCfg->tempAlertLow;
    doc["humiAlertHigh"]     = pCfg->humiAlertHigh;
    doc["humiAlertLow"]      = pCfg->humiAlertLow;
    doc["buzzerEnabled"]     = pCfg->buzzerEnabled;
    doc["lcdRotateInterval"] = pCfg->lcdRotateInterval;
    doc["lcdBacklight"]      = pCfg->lcdBacklight;
    doc["utcOffset"]         = pCfg->utcOffset;
    doc["owmApiKey"]         = pCfg->owmApiKey;
    doc["owmEnabled"]        = pCfg->owmEnabled;
    doc["owmInterval"]       = pCfg->owmInterval;
    doc["alertsEnabled"]     = pCfg->alertsEnabled;
    doc["alertsInterval"]    = pCfg->alertsInterval;
    doc["alertsRegion"]      = pCfg->alertsRegion;
    doc["stationName"]       = pCfg->stationName;

    // Beacons extras
    doc["beaconCount"]       = pCfg->beaconCount;
    JsonArray beaconsArr = doc["beacons"].to<JsonArray>();
    for (int i = 0; i < pCfg->beaconCount && i < MAX_EXTRA_BEACONS; i++) {
        JsonObject b = beaconsArr.add<JsonObject>();
        b["enabled"]     = pCfg->beacons[i].enabled;
        b["callsign"]    = pCfg->beacons[i].callsign;
        b["ssid"]        = pCfg->beacons[i].ssid;
        b["lat"]         = pCfg->beacons[i].lat;
        b["lon"]         = pCfg->beacons[i].lon;
        b["altitude"]    = pCfg->beacons[i].altitude;
        b["symbolTable"] = String(pCfg->beacons[i].symbolTable);
        b["symbolChar"]  = String(pCfg->beacons[i].symbolChar);
        b["comment"]     = pCfg->beacons[i].comment;
    }

    String json;
    serializeJson(doc, json);
    server.send(200, "application/json", json);
}

// ── API: POST configuração ──────────────────────────────────
static void handleApiConfigPost() {
    if (!server.hasArg("plain")) {
        server.send(400, "application/json", "{\"success\":false,\"message\":\"Sem dados\"}");
        return;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, server.arg("plain"));
    if (error) {
        server.send(400, "application/json", "{\"success\":false,\"message\":\"JSON inválido\"}");
        return;
    }

    // Atualiza configuração
    if (doc["wifiSSID"].is<const char*>())
        strlcpy(pCfg->wifiSSID, doc["wifiSSID"], sizeof(pCfg->wifiSSID));
    if (doc["wifiPassword"].is<const char*>())
        strlcpy(pCfg->wifiPassword, doc["wifiPassword"], sizeof(pCfg->wifiPassword));
    if (doc["wifi2SSID"].is<const char*>())
        strlcpy(pCfg->wifi2SSID, doc["wifi2SSID"], sizeof(pCfg->wifi2SSID));
    if (doc["wifi2Password"].is<const char*>())
        strlcpy(pCfg->wifi2Password, doc["wifi2Password"], sizeof(pCfg->wifi2Password));
    if (doc["aprsCallsign"].is<const char*>())
        strlcpy(pCfg->aprsCallsign, doc["aprsCallsign"], sizeof(pCfg->aprsCallsign));
    if (doc["aprsSsid"].is<int>())
        pCfg->aprsSsid = doc["aprsSsid"];
    if (doc["aprsServer"].is<const char*>())
        strlcpy(pCfg->aprsServer, doc["aprsServer"], sizeof(pCfg->aprsServer));
    if (doc["aprsPort"].is<int>())
        pCfg->aprsPort = doc["aprsPort"];
    if (doc["aprsComment"].is<const char*>())
        strlcpy(pCfg->aprsComment, doc["aprsComment"], sizeof(pCfg->aprsComment));
    if (doc["aprsLat"].is<float>())
        pCfg->aprsLat = doc["aprsLat"];
    if (doc["aprsLon"].is<float>())
        pCfg->aprsLon = doc["aprsLon"];
    if (doc["aprsAltitude"].is<int>())
        pCfg->aprsAltitude = doc["aprsAltitude"];
    if (doc["aprsSendInterval"].is<int>())
        pCfg->aprsSendInterval = doc["aprsSendInterval"];
    if (doc["aprsEnabled"].is<bool>())
        pCfg->aprsEnabled = doc["aprsEnabled"];
    if (doc["tempAlertHigh"].is<float>())
        pCfg->tempAlertHigh = doc["tempAlertHigh"];
    if (doc["tempAlertLow"].is<float>())
        pCfg->tempAlertLow = doc["tempAlertLow"];
    if (doc["humiAlertHigh"].is<float>())
        pCfg->humiAlertHigh = doc["humiAlertHigh"];
    if (doc["humiAlertLow"].is<float>())
        pCfg->humiAlertLow = doc["humiAlertLow"];
    if (doc["buzzerEnabled"].is<bool>())
        pCfg->buzzerEnabled = doc["buzzerEnabled"];
    if (doc["lcdRotateInterval"].is<int>())
        pCfg->lcdRotateInterval = doc["lcdRotateInterval"];
    if (doc["lcdBacklight"].is<bool>()) {
        pCfg->lcdBacklight = doc["lcdBacklight"];
        displaySetBacklight(pCfg->lcdBacklight);
    }
    if (doc["utcOffset"].is<int>())
        pCfg->utcOffset = doc["utcOffset"];
    if (doc["owmApiKey"].is<const char*>())
        strlcpy(pCfg->owmApiKey, doc["owmApiKey"], sizeof(pCfg->owmApiKey));
    if (doc["owmEnabled"].is<bool>())
        pCfg->owmEnabled = doc["owmEnabled"];
    if (doc["owmInterval"].is<int>())
        pCfg->owmInterval = doc["owmInterval"];
    if (doc["alertsEnabled"].is<bool>())
        pCfg->alertsEnabled = doc["alertsEnabled"];
    if (doc["alertsInterval"].is<int>())
        pCfg->alertsInterval = doc["alertsInterval"];
    if (doc["alertsRegion"].is<const char*>())
        strlcpy(pCfg->alertsRegion, doc["alertsRegion"], sizeof(pCfg->alertsRegion));
    if (doc["stationName"].is<const char*>())
        strlcpy(pCfg->stationName, doc["stationName"], sizeof(pCfg->stationName));

    // Beacons extras
    if (doc["beacons"].is<JsonArray>()) {
        JsonArray arr = doc["beacons"].as<JsonArray>();
        int idx = 0;
        memset(pCfg->beacons, 0, sizeof(pCfg->beacons));
        for (JsonObject b : arr) {
            if (idx >= MAX_EXTRA_BEACONS) break;
            pCfg->beacons[idx].enabled  = b["enabled"] | false;
            if (b["callsign"].is<const char*>())
                strlcpy(pCfg->beacons[idx].callsign, b["callsign"], sizeof(pCfg->beacons[idx].callsign));
            pCfg->beacons[idx].ssid     = b["ssid"] | -1;
            pCfg->beacons[idx].lat      = b["lat"] | 0.0f;
            pCfg->beacons[idx].lon      = b["lon"] | 0.0f;
            pCfg->beacons[idx].altitude = b["altitude"] | 0;
            if (b["symbolTable"].is<const char*>()) {
                const char* st = b["symbolTable"];
                pCfg->beacons[idx].symbolTable = st[0];
            } else {
                pCfg->beacons[idx].symbolTable = '/';
            }
            if (b["symbolChar"].is<const char*>()) {
                const char* sc = b["symbolChar"];
                pCfg->beacons[idx].symbolChar = sc[0];
            } else {
                pCfg->beacons[idx].symbolChar = 'y';
            }
            if (b["comment"].is<const char*>()) {
                strlcpy(pCfg->beacons[idx].comment, b["comment"], sizeof(pCfg->beacons[idx].comment));
            }
            idx++;
        }
        pCfg->beaconCount = idx;
    }
    if (doc["beaconCount"].is<int>() && !doc["beacons"].is<JsonArray>()) {
        pCfg->beaconCount = doc["beaconCount"];
    }

    // Salva no LittleFS
    storageSave(*pCfg);

    Serial.println(F("[WEB] Configurações atualizadas e salvas"));
    server.send(200, "application/json", "{\"success\":true,\"message\":\"Configurações salvas com sucesso!\"}");
}

// ── API: reset configuração ─────────────────────────────────
static void handleApiReset() {
    storageReset(*pCfg);
    Serial.println(F("[WEB] Configurações resetadas"));
    server.send(200, "application/json", "{\"success\":true,\"message\":\"Resetado para padrão!\"}");
}

// ── API: reset min/max ──────────────────────────────────────
static void handleApiResetMinMax() {
    sensorsResetMinMax();
    server.send(200, "application/json", "{\"success\":true,\"message\":\"Min/Max resetados!\"}");
}

// ── API: reboot ─────────────────────────────────────────────
static void handleApiReboot() {
    server.send(200, "application/json", "{\"success\":true,\"message\":\"Reiniciando...\"}");
    delay(500);
    ESP.restart();
}

// ── Página Sobre (About) ────────────────────────────────────
static const char PAGE_ABOUT[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SimpleAPRS WX - Sobre</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
:root{--bg:#0f172a;--card:#1e293b;--accent:#38bdf8;--accent2:#22d3ee;--green:#4ade80;--text:#e2e8f0;--text2:#94a3b8;--radius:16px}
body{font-family:'Segoe UI',system-ui,sans-serif;background:var(--bg);color:var(--text);min-height:100vh}
.header{background:linear-gradient(135deg,#1e3a5f,#0f172a);padding:20px;text-align:center;border-bottom:2px solid var(--accent)}
.header h1{font-size:1.5em;color:var(--accent);margin-bottom:4px}
.header p{color:var(--text2);font-size:0.85em}
.nav{display:flex;justify-content:center;gap:10px;padding:15px;background:#1a2332}
.nav a{color:var(--text2);text-decoration:none;padding:8px 18px;border-radius:8px;transition:all .2s;font-size:0.9em}
.nav a:hover,.nav a.active{background:var(--accent);color:var(--bg);font-weight:600}
.container{max-width:700px;margin:0 auto;padding:20px}
.card{background:var(--card);border-radius:var(--radius);padding:25px;margin-bottom:15px;border:1px solid #334155}
.card h2{color:var(--accent);margin-bottom:15px;font-size:1.2em}
.card p{margin-bottom:10px;line-height:1.6;color:var(--text2)}
.card a{color:var(--accent2);text-decoration:none}
.card a:hover{text-decoration:underline}
.info-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin-top:15px}
.info-item{background:#0f172a;padding:12px;border-radius:10px;text-align:center}
.info-item .label{font-size:0.75em;color:var(--text2);margin-bottom:4px}
.info-item .val{font-size:1.1em;font-weight:600;color:var(--accent)}
.logo{font-size:4em;text-align:center;margin:15px 0}
.badge{display:inline-block;padding:4px 12px;border-radius:20px;font-size:0.8em;font-weight:600;background:#065f46;color:#6ee7b7;margin:2px}
.footer{text-align:center;padding:15px;color:var(--text2);font-size:0.75em;border-top:1px solid #334155;margin-top:20px}
</style>
</head>
<body>
<div class="header">
<h1>&#x2139;&#xFE0F; Sobre o Projeto</h1>
<p>SimpleAPRS WX Station</p>
</div>
<div class="nav">
<a href="/">Dashboard</a>
<a href="/config">Configurações</a>
<a href="/about" class="active">Sobre</a>
</div>
<div class="container">
<div class="card">
<div class="logo">&#x1F321;&#xFE0F;&#x1F4E1;</div>
<h2>SimpleAPRS WX</h2>
<p>Estação meteorológica inteligente com transmissão APRS-IS, monitoramento de alertas INMET e dashboard web completo.</p>
<p>Projeto open-source para radioamadores.</p>
<p>&#x1F310; <a href="https://github.com/SimpleAPRS" target="_blank">GitHub</a></p>
</div>
<div class="card">
<h2>&#x1F4FB; Informações da Estação</h2>
<div class="info-grid">
<div class="info-item"><div class="label">Indicativo</div><div class="val" id="callsign">--</div></div>
<div class="info-item"><div class="label">QRA Locator</div><div class="val" id="qra">------</div></div>
<div class="info-item"><div class="label">Latitude</div><div class="val" id="lat">--</div></div>
<div class="info-item"><div class="label">Longitude</div><div class="val" id="lon">--</div></div>
<div class="info-item"><div class="label">Altitude</div><div class="val" id="alt">--</div></div>
<div class="info-item"><div class="label">Versão FW</div><div class="val" id="ver">--</div></div>
<div class="info-item"><div class="label">mDNS</div><div class="val" id="mdns" style="font-size:0.85em">--</div></div>
<div class="info-item"><div class="label">IP</div><div class="val" id="ip" style="font-size:0.85em">--</div></div>
</div>
</div>
<div class="card">
<h2>&#x1F6E0;&#xFE0F; Hardware</h2>
<p>
<span class="badge">ESP8266 ESP-12E</span>
<span class="badge">DHT21 (AM2301)</span>
<span class="badge">LCD 16x2 I2C</span>
<span class="badge">Buzzer</span>
</p>
</div>
<div class="card">
<h2>&#x2728; Recursos</h2>
<p>&#x2705; Dashboard web responsivo com dados em tempo real</p>
<p>&#x2705; Transmissão APRS-IS automática (pacotes WX)</p>
<p>&#x2705; Alertas meteorológicos INMET (API pública gratuita)</p>
<p>&#x2705; Melodias diferenciadas por severidade de alerta</p>
<p>&#x2705; OpenWeatherMap: vento, pressão, nuvens, chuva</p>
<p>&#x2705; Tendência barométrica com setas indicativas</p>
<p>&#x2705; QRA Locator (Maidenhead Grid Square)</p>
<p>&#x2705; OTA (atualização via WiFi)</p>
<p>&#x2705; mDNS (acesso via simpleaprs.local)</p>
<p>&#x2705; WiFi Watchdog (auto-restart após 5 min sem rede)</p>
<p>&#x2705; 14 telas LCD com rotação automática</p>
<p>&#x2705; Configuração completa via web</p>
</div>
<div class="card" style="text-align:center">
<h2>73! &#x1F4E1;</h2>
<p style="font-size:1.2em">&#x2764;&#xFE0F;</p>
<p>SimpleAPRS WX - Open Source</p>
</div>
</div>
<div class="footer">SimpleAPRS v<span id="footVer">1.0.0</span> | 73!</div>
<script>
fetch('/api/data').then(r=>r.json()).then(d=>{
  document.getElementById('callsign').textContent=d.aprsCallsign||'--';
  document.getElementById('qra').textContent=d.qraLocator||'------';
  document.getElementById('lat').textContent=d.aprsLat?Number(d.aprsLat).toFixed(4):'--';
  document.getElementById('lon').textContent=d.aprsLon?Number(d.aprsLon).toFixed(4):'--';
  document.getElementById('alt').textContent=(d.aprsAltitude||'--')+' m';
  document.getElementById('ver').textContent=d.version||'--';
  document.getElementById('mdns').textContent=d.mdns||'--';
  document.getElementById('ip').textContent=d.ip||'--';
  document.getElementById('footVer').textContent=d.version||'1.0.0';
}).catch(()=>{});
</script>
</body>
</html>
)rawliteral";

// ── Inicialização ───────────────────────────────────────────
void webserverInit(AppConfig &cfg) {
    pCfg = &cfg;

    // Páginas
    server.on("/", HTTP_GET, []() {
        server.send_P(200, "text/html", PAGE_DASHBOARD);
    });
    server.on("/config", HTTP_GET, []() {
        server.send_P(200, "text/html", PAGE_CONFIG);
    });
    server.on("/about", HTTP_GET, []() {
        server.send_P(200, "text/html", PAGE_ABOUT);
    });

    // APIs
    server.on("/api/data",         HTTP_GET,  handleApiData);
    server.on("/api/config",       HTTP_GET,  handleApiConfigGet);
    server.on("/api/config",       HTTP_POST, handleApiConfigPost);
    server.on("/api/reset",        HTTP_POST, handleApiReset);
    server.on("/api/resetminmax",  HTTP_POST, handleApiResetMinMax);
    server.on("/api/reboot",       HTTP_POST, handleApiReboot);

    // 404
    server.onNotFound([]() {
        server.send(404, "application/json", "{\"error\":\"Rota não encontrada\"}");
    });

    server.begin();
    Serial.printf("[WEB] Servidor HTTP iniciado na porta 80\n");
    Serial.printf("[WEB] Dashboard: http://%s/\n", WiFi.localIP().toString().c_str());
    Serial.printf("[WEB] Config:    http://%s/config\n", WiFi.localIP().toString().c_str());
    Serial.printf("[WEB] About:     http://%s/about\n", WiFi.localIP().toString().c_str());
    Serial.println(F("[WEB] mDNS:      http://simpleaprs.local/"));
}

void webserverHandle() {
    server.handleClient();
}
