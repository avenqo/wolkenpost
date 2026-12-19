#include "web.h"
#include "net.h"
#include "place.h"
#include "sensors.h"
#include "weather.h"
#include "warnings.h"
#include "ota.h"
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

static WebServer server(80);
static bool running = false;

// The page is plain HTML with a little script; it reads /api/status every 2 s.
static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Wolkenpost</title>
<style>
body{font-family:system-ui,sans-serif;background:#10141c;color:#e8e8ee;margin:0;padding:1rem;max-width:40rem;margin:auto}
h1{font-weight:500;margin:.2rem 0 1rem}h2{font-size:1.05rem;font-weight:600;margin:0 0 .6rem}
section{background:#1b2230;border-radius:.6rem;padding:1rem;margin-bottom:1rem}
.muted{color:#9aa3b5;font-size:.9rem}.ok{color:#7fd18b}.bad{color:#ff8a7a}.new{color:#6cb8ff;font-weight:600}
label{display:block;margin:.5rem 0 .2rem;font-size:.9rem}
input[type=text]{width:100%;box-sizing:border-box;padding:.5rem;border-radius:.4rem;border:1px solid #3a4458;background:#0f131b;color:inherit;font-size:1rem}
button{padding:.55rem 1rem;border:0;border-radius:.4rem;background:#3a6ff0;color:#fff;font-size:1rem;margin:.6rem .4rem 0 0;cursor:pointer}
button.sec{background:#3a4458}button:disabled{opacity:.45;cursor:default}
progress{width:100%;height:.9rem;margin-top:.6rem}pre{white-space:pre-wrap;font:inherit;font-size:.9rem;color:#c9cfdb;margin:.4rem 0}
.row{display:flex;gap:.6rem}.row>div{flex:1}
</style></head><body>
<h1>☁️ Wolkenpost</h1>
<section><h2>Status</h2><div id="info" class="muted">…</div></section>
<section><h2>Firmware</h2>
<div>Installiert: <b id="fw"></b></div>
<div id="latest" class="muted"></div>
<pre id="notes"></pre>
<div id="msg"></div>
<progress id="prog" max="100" value="0" hidden></progress>
<button id="check" class="sec">Jetzt prüfen</button><button id="install" hidden>Update installieren</button>
<details style="margin-top:.8rem"><summary class="muted">Firmware-Datei hochladen</summary>
<p class="muted">Nur signierte Dateien der Wolkenpost werden angenommen.</p>
<input type="file" id="file" accept=".bin"><br><button id="upload" class="sec">Hochladen und installieren</button>
</details></section>
<section><h2>Standort</h2>
<p class="muted">Koordinaten für das Wetter, Regionalschlüssel (ARS) für die Warnungen.</p>
<div class="row"><div><label for="lat">Breite</label><input type="text" id="lat" inputmode="decimal" placeholder="52.520"></div>
<div><label for="lon">Länge</label><input type="text" id="lon" inputmode="decimal" placeholder="13.405"></div></div>
<label for="ars">Regionalschlüssel (12 Ziffern)</label><input type="text" id="ars" inputmode="numeric" placeholder="110000000000">
<button id="save">Speichern</button> <span id="saved" class="muted"></span>
</section>
<section><h2>Gerät</h2><button id="restart" class="sec">Neu starten</button></section>
<script>
const $=id=>document.getElementById(id);let filled=false;
function ago(t){if(!t)return'noch nie';const d=new Date(t*1000);return d.toLocaleString('de-DE',{dateStyle:'short',timeStyle:'short'})}
async function post(url,body){const r=await fetch(url,{method:'POST',body});return r.json().catch(()=>({}))}
async function load(){
 let s;try{s=await (await fetch('/api/status')).json()}catch(e){$('info').textContent='Keine Verbindung zur Wolke …';return}
 $('info').innerHTML=`WLAN ${s.rssi} dBm · IP ${s.ip} · läuft seit ${Math.floor(s.uptime/3600)} h ${Math.floor(s.uptime%3600/60)} min`+
  (s.temp!==null?` · Innen ${s.temp.toFixed(1)} °C`:'')+`<br>Wetter: ${s.weather?'<span class=ok>ok</span>':'<span class=bad>fehlt</span>'} · Warnungen: ${s.ars?'<span class=ok>ok</span>':'<span class=bad>kein Regionalschlüssel</span>'}`;
 $('fw').textContent=s.fw;const o=s.ota;
 $('latest').innerHTML=o.available?`<span class=new>Neue Version ${o.latest} verfügbar</span>`:
  (o.latest?`Neueste Version auf GitHub: ${o.latest} – aktuell`:'Noch keine Version auf GitHub gefunden')+
  `<br>Geprüft: ${ago(o.checked)}`+(o.error?` · <span class=bad>${o.error}</span>`:'');
 $('notes').textContent=o.available?o.notes:'';
 const busy=['checking','downloading','uploading','restarting'].includes(o.phase);
 $('msg').innerHTML=o.message?`<span class=${o.phase=='failed'?'bad':'ok'}>${o.message}</span>`:'';
 $('prog').hidden=!['downloading','uploading','restarting'].includes(o.phase);$('prog').value=o.percent;
 $('install').hidden=!o.available;$('install').disabled=busy;$('check').disabled=busy;$('upload').disabled=busy;
 if(!filled){filled=true;if(s.hasCoords){$('lat').value=s.lat;$('lon').value=s.lon}$('ars').value=s.ars}
}
$('check').onclick=()=>post('/api/check').then(load);
$('install').onclick=()=>{if(confirm('Update jetzt installieren? Die Wolke startet danach neu.'))post('/api/install').then(load)};
$('restart').onclick=()=>{if(confirm('Wolke neu starten?'))post('/api/restart')};
$('save').onclick=async()=>{const f=new FormData();['lat','lon','ars'].forEach(k=>f.append(k,$(k).value.trim().replace(',','.')));
 const r=await post('/api/place',f);$('saved').textContent=r.ok?'Gespeichert':(r.error||'Fehler');$('saved').className=r.ok?'ok':'bad';filled=false;load()};
$('upload').onclick=()=>{const file=$('file').files[0];if(!file)return;
 const f=new FormData();f.append('firmware',file);const x=new XMLHttpRequest();x.open('POST','/api/upload?size='+file.size);
 $('prog').hidden=false;x.upload.onprogress=e=>{$('prog').value=e.loaded*100/e.total};x.onloadend=load;x.send(f)};
load();setInterval(load,2000);
</script></body></html>)HTML";

static const char* phaseName(OtaPhase p) {
  switch (p) {
    case OTA_CHECKING:    return "checking";
    case OTA_DOWNLOADING: return "downloading";
    case OTA_UPLOADING:   return "uploading";
    case OTA_RESTARTING:  return "restarting";
    case OTA_FAILED:      return "failed";
    default:              return "idle";
  }
}

static void sendJson(JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}

static void sendResult(bool ok, const char* error = nullptr) {
  JsonDocument doc;
  doc["ok"] = ok;
  if (error) doc["error"] = error;
  sendJson(doc, ok ? 200 : 400);
}

static void handleStatus() {
  JsonDocument doc;
  doc["fw"] = FW_VERSION;
  doc["ip"] = netIp();
  doc["rssi"] = netRssi();
  doc["uptime"] = millis() / 1000;
  if (tempValid()) doc["temp"] = tempC(); else doc["temp"] = nullptr;
  const Place& p = place();
  doc["hasCoords"] = p.hasCoords;
  if (p.hasCoords) { doc["lat"] = serialized(String(p.lat, 4)); doc["lon"] = serialized(String(p.lon, 4)); }
  doc["ars"] = p.ars;
  Weather wx;
  doc["weather"] = weatherGet(wx);
  OtaStatus o = otaStatus();
  JsonObject j = doc["ota"].to<JsonObject>();
  j["latest"] = o.latest;
  j["available"] = o.available;
  j["notes"] = o.notes;
  j["page"] = o.page;
  j["checked"] = (uint32_t)o.checkedAt;
  j["error"] = o.checkError;
  j["phase"] = phaseName(o.phase);
  j["percent"] = o.percent;
  j["message"] = o.message;
  sendJson(doc);
}

static void handlePlace() {
  String lat = server.arg("lat"), lon = server.arg("lon"), ars = server.arg("ars");
  lat.trim(); lon.trim(); ars.trim();
  if (lat.length() || lon.length()) {
    char* end1; char* end2;
    float a = strtof(lat.c_str(), &end1), b = strtof(lon.c_str(), &end2);
    if (*end1 || *end2 || !lat.length() || !lon.length() || !placeSetCoords(a, b))
      return sendResult(false, "Koordinaten ungültig (z. B. 52.520 und 13.405)");
    weatherTestOff();                                  // fetch for the new place right away
  }
  if (ars.length()) {
    if (!placeSetArs(ars.c_str())) return sendResult(false, "Regionalschlüssel: 5 bis 12 Ziffern");
    warningsTestOff();
  }
  placePrint();
  sendResult(true);
}

static void handleUploadData() {
  HTTPUpload& u = server.upload();
  switch (u.status) {
    case UPLOAD_FILE_START: otaUploadBegin(server.arg("size").toInt()); break;
    case UPLOAD_FILE_WRITE: otaUploadWrite(u.buf, u.currentSize); break;
    case UPLOAD_FILE_END:   otaUploadEnd(); break;
    case UPLOAD_FILE_ABORTED: otaUploadAbort(); break;
    default: break;
  }
}

static void handleUploadDone() {
  OtaStatus o = otaStatus();
  sendResult(o.phase == OTA_RESTARTING, o.phase == OTA_RESTARTING ? nullptr : o.message);
}

static void start() {
  static bool routes = false;
  if (!routes) {
  routes = true;
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/place", HTTP_POST, handlePlace);
  server.on("/api/check", HTTP_POST, [] { otaCheckNow(); sendResult(true); });
  server.on("/api/install", HTTP_POST, [] {
    bool ok = otaInstallNow();
    sendResult(ok, ok ? nullptr : "Kein Update verfügbar oder es läuft schon eines");
  });
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
  server.on("/api/restart", HTTP_POST, [] { sendResult(true); delay(300); ESP.restart(); });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  }
  server.begin();
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  running = true;
  Serial.printf("[web] http://%s.local or http://%s\n", HOSTNAME, netIp().c_str());
}

void webStop() {
  if (!running) return;
  server.stop();
  MDNS.end();
  running = false;
  Serial.println("[web] stopped");
}

void webUpdate(uint32_t now) {
  (void)now;
  if (netOnline()) {
    if (!running) start();
    server.handleClient();
  } else if (running) {
    webStop();
  }
}
