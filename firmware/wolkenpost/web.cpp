#include "web.h"
#include "net.h"
#include "place.h"
#include "sensors.h"
#include "weather.h"
#include "warnings.h"
#include "ota.h"
#include "display.h"
#include "calib.h"
#include "light.h"
#include "layers.h"
#include "settings.h"
#include "telegram.h"
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_system.h>

static WebServer server(80);
static bool running = false;
static char lang[3] = "en";            // web interface language, flash namespace "web" key "lang"; English by default

// The language is read from flash on first use, so the display texts get it right after power-on too.
static void loadLang() {
  static bool loaded = false;
  if (loaded) return;
  loaded = true;
  Preferences prefs;
  if (prefs.begin("web", true)) {                    // fails when nothing was ever saved
    String l = prefs.getString("lang", "en");
    if (l == "de" || l == "en") strlcpy(lang, l.c_str(), sizeof lang);
    prefs.end();
  }
}

bool uiEnglish() {
  loadLang();
  return lang[0] == 'e';
}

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
input[type=text],input[type=number],input[type=password]{width:100%;box-sizing:border-box;padding:.5rem;border-radius:.4rem;border:1px solid #3a4458;background:#0f131b;color:inherit;font-size:1rem}
button{padding:.55rem 1rem;border:0;border-radius:.4rem;background:#3a6ff0;color:#fff;font-size:1rem;margin:.6rem .4rem 0 0;cursor:pointer}
button.sec{background:#3a4458}button:disabled{opacity:.45;cursor:default}
progress{width:100%;height:.9rem;margin-top:.6rem}pre{white-space:pre-wrap;font:inherit;font-size:.9rem;color:#c9cfdb;margin:.4rem 0}
.row{display:flex;gap:.6rem}.row>div{flex:1}
.chips{display:flex;flex-wrap:wrap;gap:.3rem}.chips button{margin:0;padding:.4rem .7rem;background:#3a4458}.chips button.on{background:#3a6ff0}
.chips label{display:inline-flex;align-items:center;gap:.25rem;margin:0 .8rem 0 0;font-size:1rem}
.gains{display:grid;grid-template-columns:auto 1fr 2.6rem;gap:.15rem .5rem;align-items:center;margin-top:.4rem}
.gains b{grid-column:1/4;font-weight:600;margin-top:.5rem}.gains input{width:100%}.gains span{text-align:right;font-variant-numeric:tabular-nums}
.r{color:#ff8a7a}.g{color:#7fd18b}.b{color:#6cb8ff}
.cols{display:grid;grid-template-columns:auto 3.5rem auto;gap:.4rem .6rem;align-items:center}
input[type=color]{width:3.5rem;height:2rem;border:0;background:none;padding:0}
.light{display:grid;grid-template-columns:auto 1fr 2.6rem;gap:.2rem .5rem;align-items:center;margin-top:.4rem}
.light b{grid-column:1/4;font-weight:600;margin-top:.6rem}.light input[type=range]{width:100%}.light span.v{text-align:right;font-variant-numeric:tabular-nums}
.light .ldr{display:flex;gap:.4rem;align-items:center}.light .ldr input{width:6rem}.light .ldr button{margin:0;padding:.35rem .7rem}
.now{font-size:1.05rem}.now b{font-variant-numeric:tabular-nums}
#pxgrid{display:flex;gap:6px;margin:.4rem 0;user-select:none}#pxgrid>div{flex:1;display:grid;grid-template-columns:repeat(8,1fr);gap:2px}
#pxgrid>div>div{aspect-ratio:1;background:#2a3242;border-radius:2px;cursor:pointer;border:1px solid transparent;box-sizing:border-box}
#pxgrid div.sel{border-color:#fff}#pxgrid div.mk{border-color:#fff;outline:2px solid #3a6ff0}
.pages{display:grid;grid-template-columns:1fr 5rem auto;gap:.35rem .6rem;align-items:center}.pages input{width:100%}
.pages b,.cols b{grid-column:1/4;font-weight:600;margin-top:.6rem}
.tgrow{display:grid;grid-template-columns:1fr 1fr auto;gap:.4rem;margin:.3rem 0}.tgrow button{margin:0}
.fixed{display:grid;grid-template-columns:1fr auto;gap:.3rem .8rem}.fixed b{text-align:right;font-variant-numeric:tabular-nums}
textarea{width:100%;box-sizing:border-box;min-height:8rem;background:#0f131b;color:inherit;border:1px solid #3a4458;border-radius:.4rem;font-family:monospace;font-size:.9rem;padding:.5rem}
body.wait{visibility:hidden}
.tabs{margin:0 0 1rem}.tabs button{font-size:1rem;padding:.5rem 1rem}
</style></head><body class="wait">
<div style="display:flex;justify-content:space-between;align-items:center"><h1>☁️ Wolkenpost</h1>
<select id="lang" aria-label="Language / Sprache" style="font-size:1rem;padding:.3rem;border-radius:.4rem;background:#1b2230;color:inherit;border:1px solid #3a4458">
<option value="en">English</option><option value="de">Deutsch</option></select></div>
<div class="chips tabs" id="tabs"><button data-t="main">Übersicht</button><button data-t="msg">Nachrichten</button><button data-t="pages">Seitenwechsel und Zeiten</button><button data-t="light">Helligkeit und Farben</button><button data-t="temp">Temperatur</button><button data-t="cal">Kalibrierung</button><button data-t="place">Standort</button><button data-t="info">Info</button></div>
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
<section data-tab="place"><h2>Standort</h2>
<p class="muted">Koordinaten für das Wetter, Regionalschlüssel (ARS) für die Warnungen.</p>
<div class="row"><div><label for="lat">Breite</label><input type="text" id="lat" inputmode="decimal" placeholder="52.520"></div>
<div><label for="lon">Länge</label><input type="text" id="lon" inputmode="decimal" placeholder="13.405"></div></div>
<label for="ars">Regionalschlüssel (12 Ziffern)</label><input type="text" id="ars" inputmode="numeric" placeholder="110000000000">
<button id="save">Speichern</button> <span id="saved" class="muted"></span>
</section>
<section data-tab="msg"><h2>Nachrichten (Telegram)</h2>
<p class="muted">Über einen eigenen Telegram-Bot kann man der Wolke schreiben. Den Bot legt man in Telegram bei @BotFather
mit /newbot an und trägt sein Token hier ein. Die Wolke fragt alle 10 Minuten nach neuen Nachrichten. Nur freigegebene
Chat-IDs kommen auf die Anzeige; wer unbekannt schreibt, bekommt seine ID als Antwort und erscheint hier zum Freigeben.</p>
<div id="tgstate" class="muted">…</div>
<label for="tgtok">Bot-Token (wird nicht wieder angezeigt)</label><input type="password" id="tgtok" autocomplete="off" spellcheck="false">
<label>Freigegebene Chats: Chat-ID und Präfix, der vor der Nachricht steht (leer = kein Präfix)</label><div id="tgrows"></div><button id="tgadd" class="sec">Chat hinzufügen</button><br>
<button id="tgsave">Speichern</button><button id="tgpoll" class="sec">Jetzt abrufen</button><button id="tgclear" class="sec">Token löschen</button> <span id="tgsaved" class="muted"></span>
<div id="tgunk" style="margin-top:.6rem"></div>
<label>Gespeichert auf der Wolke</label>
<div class="fixed" id="tgmsgs"></div>
<details style="margin-top:.8rem"><summary class="muted">So schreibt man der Wolke</summary><div id="tghelp" class="muted"></div></details>
</section>
<section data-tab="msg"><h2>Anzeige der Nachrichten</h2>
<div class="setblock" data-b="msg"><div class="pages sets"></div><div class="cols setcols"></div>
<button class="ssave">Speichern</button><button class="sec sdef">Standardwerte</button> <span class="ssaved muted"></span></div>
</section>
<section data-tab="pages"><h2>Seitenwechsel</h2>
<p class="muted">Wie viele Sekunden jede Seite der normalen Anzeige stehen bleibt, bevor die nächste kommt. 0 schaltet eine
Seite ab. Seiten ohne Daten (kein Wetter, kein Sensor, Mond tagsüber) werden übersprungen. Ein Tippen auf den Ring
blättert sofort weiter.</p>
<div class="pages" id="pages"></div>
<button id="psave">Speichern</button><button id="pdef" class="sec">Standardwerte</button> <span id="psaved" class="muted"></span>
</section>
<section data-tab="light"><h2>Helligkeit</h2>
<p class="muted">Der Lichtsensor misst von 0 (dunkel) bis 4095 (sehr hell). Vier Stufen legen fest, wie hell Anzeige und Halo
bei welchem Lichtwert leuchten (0 bis 255); zwischen zwei Stufen geht es gleitend über, unter der ersten und über der
letzten bleibt es bei deren Werten. Änderungen wirken sofort, „Speichern“ macht sie dauerhaft.</p>
<div class="now">Lichtsensor jetzt: <b id="ldrv">…</b> <span id="ldrmode" class="muted"></span><br>
Anzeige <b id="dlv"></b> · Halo <b id="hlv"></b></div>
<progress id="ldrbar" max="4095" value="0"></progress>
<div class="light" id="pts"></div>
<label>Nachtlicht: der Halo leuchtet warm statt in den Wetterfarben</label>
<div class="row"><div><label for="nb">unter Lichtwert</label><input type="number" id="nb" min="0" max="4095"></div>
<div><label for="da">Wetterfarben wieder über</label><input type="number" id="da" min="0" max="4095"></div></div>
<button id="lsave">Speichern</button><button id="lrevert" class="sec">Verwerfen</button><button id="ldef" class="sec">Standardwerte</button>
<div id="lstate" class="muted"></div><pre id="lerr" class="bad"></pre>
</section>
<section data-tab="temp"><h2>Raumtemperatur</h2>
<p class="muted">Zeigt der Sensor zu viel oder zu wenig, hier die Korrektur in Grad eintragen (zum Beispiel 1 oder -0,5).
Sie wird zum Messwert addiert; die Anzeige rundet auf halbe Grad.</p>
<div class="now">Sensor misst <b id="traw">…</b> · angezeigt wird <b id="tcor">…</b></div>
<label for="toff">Korrektur in °C (−10 bis 10)</label><input type="number" id="toff" step="0.1" min="-10" max="10" style="max-width:8rem">
<button id="tsave">Speichern</button> <span id="tsaved" class="muted"></span>
</section>
<section data-tab="temp"><h2>Temperaturfarben</h2>
<p class="muted">Die Kalt- und Warm-Schwellen legen fest, ab wann eine Temperatur in der Kalt- oder Warm-Farbe erscheint.</p>
<div class="setblock" data-b="temp"><div class="pages sets"></div><div class="cols setcols"></div>
<button class="ssave">Speichern</button><button class="sec sdef">Standardwerte</button> <span class="ssaved muted"></span></div>
</section>
<section data-tab="pages"><h2>Zeiten und Überblenden</h2>
<div class="setblock" data-b="time"><div class="pages sets"></div><div class="cols setcols"></div>
<button class="ssave">Speichern</button><button class="sec sdef">Standardwerte</button> <span class="ssaved muted"></span></div>
</section>
<section data-tab="light"><h2>Farben</h2>
<p class="muted">Die Farben für Uhrzeit, Datum, Mond und Raumtemperatur stehen unter „Kalibrierung“, weil sie dort mit der Vorschau eingestellt werden.</p>
<div class="setblock" data-b="col"><div class="pages sets"></div><div class="cols setcols"></div>
<button class="ssave">Speichern</button><button class="sec sdef">Standardwerte</button> <span class="ssaved muted"></span></div>
</section>
<section data-tab="info"><h2>Feste Werte</h2>
<p class="muted">Diese Werte stehen fest in der Firmware und lassen sich hier nur ansehen.</p>
<div class="fixed" id="fixed"></div>
</section>
<section data-tab="cal"><h2>Farben und Kalibrierung</h2>
<p class="muted">Die Vorschau zeigt eine Testfarbe auf den gewählten Modulen statt der normalen Anzeige.
Sie endet 5 Minuten nach der letzten Änderung von selbst. Module zählen von links nach rechts, von vorn gesehen.
Werte unter 255 dunkeln einen Kanal ab; das dunkelste Modul ist der Maßstab.</p>
<label>Vorschau</label>
<div class="chips" id="views"></div>
<label>Module in der Vorschau</label>
<div class="chips" id="mods"></div>
<label for="lvl">Helligkeit der Vorschau: <span id="lvlv"></span> <span class="muted">(im Betrieb gerade <span id="lvlnow">…</span>)</span></label>
<input type="range" id="lvl" min="2" max="160" style="width:100%">
<label>Modulwerte gelten für</label>
<p class="muted">Die Module ändern ihre Farbe mit der Helligkeit unterschiedlich. Darum gibt es zwei Sätze: einen für dunkel
und einen für hell. Dazwischen rechnet die Wolke um. Satz wählen (die Vorschau springt auf seine Helligkeit), Module angleichen, dann den anderen Satz.</p>
<div class="chips" id="calsets"></div>
<div class="gains" id="gains"></div>
<label>Einzelne Pixel</label>
<p class="muted">Ein Feld antippen: das Pixel blinkt auf der Wolke (die Vorschau geht dafür an), damit man es findet. Mit
den drei Reglern darunter seine Farbe einstellen; 255 heißt unverändert. Beim Schieben leuchtet es ruhig in der
eingestellten Farbe, so lässt es sich direkt mit den Nachbarn vergleichen; 3 Sekunden danach blinkt es wieder. Farbige Felder sind schon angepasst,
in ihrer Farbe. Erst „Speichern“ unten macht es dauerhaft.</p>
<div id="pxgrid"></div>
<div id="pxedit" hidden><div class="gains" id="pxsl"></div>
<button id="pxreset" class="sec">Pixel zurücksetzen</button><button id="pxunmark" class="sec">Nicht mehr blinken</button></div>
<label for="pxcmds">Alle angepassten Pixel (nur lesen, zum Kopieren als Sicherung)</label>
<textarea id="pxcmds" readonly spellcheck="false"></textarea>
<label>Farben der Anzeige</label>
<div class="cols">
<span>Uhrzeit</span><input type="color" id="col0"><span class="muted" id="col0v"></span>
<span>Datum</span><input type="color" id="col1"><span class="muted" id="col1v"></span>
<span>Mond (Modul 2 und 3)</span><input type="color" id="col2"><span class="muted" id="col2v"></span>
<span>Raumtemperatur (zwischen Kalt und Warm)</span><input type="color" id="col3"><span class="muted" id="col3v"></span>
</div>
<button id="coldef" class="sec">Standardfarben</button>
<details style="margin-top:.8rem"><summary class="muted">Alle Werte als Befehle wie im Testprogramm (Sichern und Einfügen)</summary>
<p class="muted">p 2 165 210 210 · p a b-10 · x 5 3 200 255 255 – eine Zeile pro Befehl. Das Feld zeigt die aktuellen Werte.</p>
<textarea id="cmds" spellcheck="false"></textarea><button id="cmdgo" class="sec">Übernehmen</button><pre id="cmderr" class="bad"></pre>
</details>
<button id="calsave">Speichern</button><button id="calrevert" class="sec">Verwerfen</button><button id="calreset" class="sec">Alles zurücksetzen</button>
<div id="calstate" class="muted"></div>
</section>
<section><h2>Gerät</h2><button id="restart" class="sec">Neu starten</button></section>
<script>
const $=id=>document.getElementById(id);let filled=false,tfilled=false,langSet=false;
// ---------- language: the page is written in German; EN translates it (English is the default) ----------
const EN={
'Installiert:':'Installed:','Jetzt prüfen':'Check now','Update installieren':'Install update','Firmware-Datei hochladen':'Upload a firmware file',
'Nur signierte Dateien der Wolkenpost werden angenommen.':'Only signed Wolkenpost files are accepted.','Hochladen und installieren':'Upload and install',
'Standort':'Location','Koordinaten für das Wetter, Regionalschlüssel (ARS) für die Warnungen.':'Coordinates for the weather, regional key (ARS) for the warnings.',
'Breite':'Latitude','Länge':'Longitude','Regionalschlüssel (12 Ziffern)':'Regional key (12 digits)','Speichern':'Save',
'Seitenwechsel':'Page rotation',
'Wie viele Sekunden jede Seite der normalen Anzeige stehen bleibt, bevor die nächste kommt. 0 schaltet eine Seite ab. Seiten ohne Daten (kein Wetter, kein Sensor, Mond tagsüber) werden übersprungen. Ein Tippen auf den Ring blättert sofort weiter.':
 'How many seconds each page of the normal display stays before the next one comes. 0 switches a page off. Pages without data (no weather, no sensor, moon in the daytime) are skipped. A tap on the ring turns the page at once.',
'Standardwerte':'Defaults','Helligkeit':'Brightness',
'Der Lichtsensor misst von 0 (dunkel) bis 4095 (sehr hell). Vier Stufen legen fest, wie hell Anzeige und Halo bei welchem Lichtwert leuchten (0 bis 255); zwischen zwei Stufen geht es gleitend über, unter der ersten und über der letzten bleibt es bei deren Werten. Änderungen wirken sofort, „Speichern“ macht sie dauerhaft.':
 'The light sensor reads from 0 (dark) to 4095 (very bright). Four steps set how bright the display and the halo are at which light value (0 to 255); between two steps the level changes smoothly, below the first and above the last it stays at their values. Changes apply at once, “Save” keeps them.',
'Lichtsensor jetzt:':'Light sensor now:','Anzeige':'Display','Nachtlicht: der Halo leuchtet warm statt in den Wetterfarben':'Night light: the halo glows warm instead of in the weather colours',
'unter Lichtwert':'below light value','Wetterfarben wieder über':'weather colours again above','Verwerfen':'Discard','Raumtemperatur':'Room temperature',
'Zeigt der Sensor zu viel oder zu wenig, hier die Korrektur in Grad eintragen (zum Beispiel 1 oder -0,5). Sie wird zum Messwert addiert; die Anzeige rundet auf halbe Grad.':
 'If the sensor reads too high or too low, enter the correction in degrees here (for example 1 or -0.5). It is added to the reading; the display rounds to half degrees.',
'Sensor misst':'Sensor reads','· angezeigt wird':'· shown','Korrektur in °C (−10 bis 10)':'Correction in °C (−10 to 10)',
'Farben und Kalibrierung':'Colours and calibration',
'Die Vorschau zeigt eine Testfarbe auf den gewählten Modulen statt der normalen Anzeige. Sie endet 5 Minuten nach der letzten Änderung von selbst. Module zählen von links nach rechts, von vorn gesehen. Werte unter 255 dunkeln einen Kanal ab; das dunkelste Modul ist der Maßstab.':
 'The preview shows a test colour on the selected modules instead of the normal display. It ends by itself 5 minutes after the last change. Modules count from left to right, seen from the front. Values below 255 dim a channel; the darkest module is the reference.',
'Vorschau':'Preview','Module in der Vorschau':'Modules in the preview','Helligkeit der Vorschau:':'Preview brightness:','(im Betrieb gerade':'(in operation now',
'Einzelne Pixel':'Single pixels',
'Ein Feld antippen: das Pixel blinkt auf der Wolke (die Vorschau geht dafür an), damit man es findet. Mit den drei Reglern darunter seine Farbe einstellen; 255 heißt unverändert. Beim Schieben leuchtet es ruhig in der eingestellten Farbe, so lässt es sich direkt mit den Nachbarn vergleichen; 3 Sekunden danach blinkt es wieder. Farbige Felder sind schon angepasst, in ihrer Farbe. Erst „Speichern“ unten macht es dauerhaft.':
 'Tap a cell: the pixel blinks on the cloud (the preview turns on for it), so you can find it. Set its colour with the three sliders below; 255 means unchanged. While you slide it glows steadily in the set colour, so you can compare it with its neighbours right away; 3 seconds later it blinks again. Coloured cells are already adjusted and shown in their colour. Only “Save” below keeps it.',
'Pixel zurücksetzen':'Reset pixel','Alle angepassten Pixel (nur lesen, zum Kopieren als Sicherung)':'All adjusted pixels (read-only, copy it as a backup)','Pixel: Spalte {0}, Zeile {1}':'Pixel: column {0}, row {1}',
'Pixel übernehmen':'Apply pixels','Nicht mehr blinken':'Stop blinking','Farben der Anzeige':'Display colours','Uhrzeit':'Clock','Datum':'Date',
'Mond (Modul 2 und 3)':'Moon (modules 2 and 3)','Raumtemperatur (zwischen Kalt und Warm)':'Room temperature (between cold and warm)','Standardfarben':'Default colours',
'Alle Werte als Befehle wie im Testprogramm (Sichern und Einfügen)':'All values as commands like in the test program (back up and paste)',
'p 2 165 210 210 · p a b-10 · x 5 3 200 255 255 – eine Zeile pro Befehl. Das Feld zeigt die aktuellen Werte.':'p 2 165 210 210 · p a b-10 · x 5 3 200 255 255 – one command per line. The field shows the current values.',
'Übernehmen':'Apply','Alles zurücksetzen':'Reset everything','Gerät':'Device','Neu starten':'Restart',
'noch nie':'never','gestartet durch: {0}':'started by: {0}','Einschalten':'power on','Neustart':'restart','Absturz':'crash','Watchdog (hing fest)':'watchdog (it hung)','Spannungseinbruch':'power dip (brownout)','anderer Grund':'other reason','Keine Verbindung zur Wolke …':'No connection to the cloud …','WLAN {0} dBm · IP {1} · läuft seit {2} h {3} min':'Wi-Fi {0} dBm · IP {1} · running for {2} h {3} min',
'Innen {0} °C':'Indoor {0} °C','Wetter:':'Weather:','kein Standort':'no location','kein Internet':'no internet','Uhrzeit fehlt':'no time yet','noch kein Abruf':'not fetched yet',
'letzter Abruf {0}, Antwort {1}, zuletzt ok {2}':'last request {0}, answer {1}, last ok {2}','Warnungen:':'Warnings:','fehlt':'missing','kein Regionalschlüssel':'no regional key',
'Neue Version {0} verfügbar':'New version {0} available','Neueste Version auf GitHub: {0} – aktuell':'Latest version on GitHub: {0} – up to date',
'Noch keine Version auf GitHub gefunden':'No version found on GitHub yet','Geprüft: {0}':'Checked: {0}','kein Sensor':'no sensor',
'Update jetzt installieren? Die Wolke startet danach neu.':'Install the update now? The cloud restarts afterwards.','Wolke neu starten?':'Restart the cloud?',
'Gespeichert':'Saved','Fehler':'Error','Aus':'Off','Mond':'Moon','Einstellungen':'Settings','Kalibrierung':'Calibration','Weiß':'White','Rot':'Red','Grün':'Green','Blau':'Blue',
'Ungespeicherte Änderungen':'Unsaved changes','ohne Speichern gehen sie beim Neustart verloren.':'without saving they are lost at the next restart.','Gespeichert.':'Saved.',
'Modul {0}':'Module {0}','Dunkel (Stufe {0})':'Dark (level {0})','Stufe dunkel':'Dark level','Stufe hell':'Bright level','Dunkel muss kleiner als Hell sein':'Dark must be below bright','Hell (Stufe {0})':'Bright (level {0})','Modulwerte gelten für':'Module values apply to',
'Die Module ändern ihre Farbe mit der Helligkeit unterschiedlich. Darum gibt es zwei Sätze: einen für dunkel und einen für hell. Dazwischen rechnet die Wolke um. Satz wählen (die Vorschau springt auf seine Helligkeit), Module angleichen, dann den anderen Satz.':'The modules change colour differently with brightness, so there are two sets: one for dark and one for bright. The cloud interpolates in between. Pick a set (the preview jumps to its level), match the modules, then do the other set.','x Spalte Zeile R G B':'x column row R G B','Speichern fehlgeschlagen':'Saving failed',
'Alle ungespeicherten Änderungen verwerfen?':'Discard all unsaved changes?',
'Alle Module und Pixel auf 255 und Standardfarben setzen? Erst „Speichern“ macht das dauerhaft.':'Set all modules and pixels to 255 and the default colours? Only “Save” makes it permanent.',
'Stufe 1 – dunkel':'Step 1 – dark','Stufe 2':'Step 2','Stufe 3':'Step 3','Stufe 4 – hell':'Step 4 – bright','(Nachtlicht)':'(night light)','(Tag)':'(day)',
'Lichtwert':'Light value','jetzt':'now','aktuellen Wert des Lichtsensors übernehmen':'take the current value of the light sensor',
'Alle Helligkeitswerte auf die Standardwerte setzen? Erst „Speichern“ macht das dauerhaft.':'Set all brightness values to the defaults? Only “Save” makes it permanent.',
'Standardwerte eingetragen – zum Übernehmen „Speichern“':'Defaults filled in – press “Save” to apply them',
'Wetter jetzt':'Weather now','Wetter heute (tiefste und höchste)':'Weather today (low and high)','Mond (nur abends und nachts)':'Moon (evening and night only)',
'Koordinaten ungültig (z. B. 52.520 und 13.405)':'Invalid coordinates (e.g. 52.520 and 13.405)','Regionalschlüssel: 5 bis 12 Ziffern':'Regional key: 5 to 12 digits',
'Sekunden 0 bis 60, ganze Zahlen':'Seconds 0 to 60, whole numbers','Flash-Fehler':'Flash error','Lichtwerte 0 bis 4095':'Light values 0 to 4095',
'Helligkeit 0 bis 255':'Brightness 0 to 255','Modul 1 bis 4':'Module 1 to 4','Farbe ungültig':'Invalid colour','Wert ungültig':'Invalid value',
'Übersicht':'Overview','Seitenwechsel und Zeiten':'Pages and times','Helligkeit und Farben':'Brightness and colours','Temperatur':'Temperature','Info':'Info',
'Anzeige der Nachrichten':'Showing messages','Zeiten und Überblenden':'Times and fades',
'Die Kalt- und Warm-Schwellen legen fest, ab wann eine Temperatur in der Kalt- oder Warm-Farbe erscheint.':'The cold and warm thresholds set from when on a temperature shows in the cold or warm colour.',
'Die Farben für Uhrzeit, Datum, Mond und Raumtemperatur stehen unter „Kalibrierung“, weil sie dort mit der Vorschau eingestellt werden.':'The colours for clock, date, moon and room temperature are under “Calibration”, where they are set with the preview.',
'Wird geprüft …':'Checking …','Neueste Version auf GitHub: {0}':'Latest version on GitHub: {0}',
'Feste Werte':'Fixed values','Diese Werte stehen fest in der Firmware und lassen sich hier nur ansehen.':'These values are fixed in the firmware and can only be viewed here.',
'Zeiten':'Times','Temperaturfarben':'Temperature colours','Überblenden':'Fades','Farben':'Colours','Halo nach Wetter':'Halo by weather','Farbe':'Colour',
'Anzeige an nach der letzten Bewegung':'Display stays on after the last motion','„Willkommen zurück“ nach (0 = aus)':'“Welcome back” after (0 = off)',
'Pause beim 3-Sekunden-Halten':'Pause when held for 3 seconds','Raum: Kalt-Farbe unter':'Indoor: cold colour below','Raum: Warm-Farbe über':'Indoor: warm colour above',
'Draußen: Kalt-Farbe unter':'Outdoor: cold colour below','Draußen: Warm-Farbe über':'Outdoor: warm colour above','Anzeige an und aus':'Display on and off',
'Halo':'Halo','Nachtlicht und „Willkommen zurück“':'Night light and “Welcome back”','Laufschrift und Außentemperatur':'Scrolling text and outdoor temperature',
'Kalt und Tiefstwert':'Cold and daily low','Warm und Höchstwert':'Warm and daily high','Sonnig':'Sunny','Klar (nachts)':'Clear (night)',
'Leicht bewölkt':'Partly cloudy','Leicht bewölkt (nachts)':'Partly cloudy (night)','Bewölkt':'Cloudy','Nebel':'Fog','Regen':'Rain','Schnee':'Snow','Gewitter':'Thunderstorm',
'{0} bis {1}':'{0} to {1}','Die Kalt-Schwelle muss unter der Warm-Schwelle liegen':'The cold threshold must be below the warm threshold',
'Warnungen unterbrechen die Anzeige ab Stufe':'Warnings interrupt the display from level','Durchläufe einer Warnung':'Passes of a warning',
'Halo bei Warnung, wenn niemand da ist':'Halo for a warning while nobody is present','Warnquellen':'Warning sources','Warnungen abrufen alle':'Warnings fetched every',
'Wetter abrufen alle':'Weather fetched every','Silvester-Countdown':'New Year countdown','an':'on','Update-Prüfung':'Update check','täglich':'daily',
'Stromgrenze':'Current limit','Zeitzone':'Time zone','WLAN-Hotspot':'Wi-Fi hotspot','Hotspot öffnet ohne WLAN nach':'Hotspot opens without Wi-Fi after',
'Name im Netz':'Network name','Tippen: kürzer als':'Tap: shorter than','Doppeltippen: zweites Tippen innerhalb':'Double tap: second tap within',
'Halten für Pause':'Hold for pause','Halten für Info':'Hold for info',
'Kein Update verfügbar oder es läuft schon eines':'No update available, or one is already running','Korrektur -10 bis 10 °C':'Correction -10 to 10 °C',
'Modul 1 bis 4 oder a':'Module 1 to 4 or a','Werte 0 bis 255':'Values 0 to 255','Schritte wie r-10, g+5, b-20':'Steps like r-10, g+5, b-20',
'p <Modul> <r> <g> <b> oder p <Modul> b-10':'p <module> <r> <g> <b> or p <module> b-10','x <x> <y> <r> <g> <b> oder x <x> <y> zum Markieren':'x <x> <y> <r> <g> <b> or x <x> <y> to mark',
'x 0 bis 31, y 0 bis 7':'x 0 to 31, y 0 to 7','unbekannter Befehl (p oder x)':'unknown command (p or x)',
'Nacht-Schwelle muss unter der Tag-Schwelle liegen (0 bis 4095)':'The night threshold must be below the day threshold (0 to 4095)',
'Die Lichtwerte müssen von Stufe zu Stufe steigen':'The light values must rise from step to step',
'Keine Firmware-Datei im Release':'No firmware file in the release','Lade herunter …':'Downloading …','Download-Adresse ungültig':'Invalid download address',
'Wartet auf den Download …':'Waiting for the download …','Es läuft schon ein Update':'An update is already running','Wird hochgeladen …':'Uploading …',
'Hochladen abgebrochen':'Upload aborted','Dateigröße fehlt':'File size missing','Datei installiert, Neustart …':'File installed, restarting …',
'Nachrichten (Telegram)':'Messages (Telegram)','Nachrichten':'Messages',
'Über einen eigenen Telegram-Bot kann man der Wolke schreiben. Den Bot legt man in Telegram bei @BotFather mit /newbot an und trägt sein Token hier ein. Die Wolke fragt alle 10 Minuten nach neuen Nachrichten. Nur freigegebene Chat-IDs kommen auf die Anzeige; wer unbekannt schreibt, bekommt seine ID als Antwort und erscheint hier zum Freigeben.':
 'You can write to the cloud through your own Telegram bot. Create the bot in Telegram with @BotFather and /newbot, then enter its token here. The cloud checks for new messages every 10 minutes. Only allowed chat IDs reach the display; whoever writes without being known gets their ID as a reply and shows up here to be allowed.',
'Bot-Token (wird nicht wieder angezeigt)':'Bot token (is not shown again)','Freigegebene Chats: Chat-ID und Präfix, der vor der Nachricht steht (leer = kein Präfix)':'Allowed chats: chat ID and the prefix shown before the message (empty = no prefix)',
'Chat hinzufügen':'Add chat','Präfix, z. B. Oma':'Prefix, e.g. Grandma','Entfernen':'Remove',
'Jetzt abrufen':'Check now','Token löschen':'Delete token','Gespeichert auf der Wolke':'Stored on the cloud','So schreibt man der Wolke':'How to write to the cloud',
'Kein Token':'No token','Token gespeichert':'Token saved','Bot @{0}':'Bot @{0}','gespeichert – leer lassen, um es zu behalten':'saved – leave empty to keep it',
'{0} ({1}) hat geschrieben, ist aber nicht freigegeben:':'{0} ({1}) wrote but is not allowed:','Freigeben':'Allow','Löschen':'Delete','Nichts gespeichert.':'Nothing stored.',
'wartet auf Tippen':'waits for a tap','Countdown bis {0}':'Countdown to {0}','von {0}':'from {0}',
'Token wirklich löschen? Die Wolke bekommt dann keine Nachrichten mehr.':'Really delete the token? The cloud then gets no more messages.',
'Token sieht nicht richtig aus (Zahl:Zeichenfolge von @BotFather)':'The token does not look right (number:characters from @BotFather)',
'Chat-IDs: Zahlen, mit Komma getrennt (höchstens 6)':'Chat IDs: numbers separated by commas (at most 6)','Nummer unbekannt':'Unknown number',
'Antwort 401: Token falsch':'answer 401: wrong token','Zeitraum-Nachricht ohne Laufschrift: Dauer':'Period message that fits without scrolling: time','Intervall Countdown-Anzeige (ca.)':'Countdown display interval (approx.)','Laufschrift: Durchläufe pro Anzeige':'Scrolling text: run-throughs each time',
'Telegram abrufen alle':'Telegram checked every','Ungelesene Nachricht verfällt':'Unread message expires at','Ungelesene Nachricht läuft alle':'Unread message scrolls every'};
const EN_RE=[[/^GitHub nicht erreichbar \((.*)\)$/,'GitHub not reachable ($1)'],[/^Download fehlgeschlagen \((.*)\)$/,'Download failed ($1)'],
 [/^Update nicht möglich: (.*)$/,'Update not possible: $1'],[/^Download abgebrochen \((\d+) von (\d+) Bytes\)$/,'Download aborted ($1 of $2 bytes)'],
 [/^Abgelehnt: (.*)$/,'Rejected: $1'],[/^Version (.*) installiert, Neustart …$/,'Version $1 installed, restarting …'],
 [/^Schreiben fehlgeschlagen: (.*)$/,'Write failed: $1'],[/^Datei unvollständig \((\d+) von (\d+) Bytes\)$/,'File incomplete ($1 of $2 bytes)']];
let LANG='en';
function T(s,...a){if(s==null)return s;let k=String(s).replace(/\s+/g,' ').trim(),r=k;
 if(LANG!='de'){if(EN[k]!==undefined)r=EN[k];else for(const[re,t]of EN_RE)if(re.test(k)){r=k.replace(re,t);break}}
 return r.replace(/\{(\d)\}/g,(m,i)=>a[i])}
function TE(e){return e?String(e).split('\n').map(l=>{const i=l.lastIndexOf(': ');return i<0?T(l):l.slice(0,i+2)+T(l.slice(i+2))}).join('\n'):e}   // server error lines "command: reason"
const STATIC=[];   // text nodes and attributes of the page as written (German)
(function(){const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT,{acceptNode:n=>/^(SCRIPT|STYLE|TEXTAREA|OPTION)$/.test(n.parentNode.nodeName)||!n.nodeValue.trim()?2:1});
 for(let n;n=w.nextNode();)STATIC.push([n,null,n.nodeValue]);
 document.querySelectorAll('[title],[placeholder]').forEach(e=>['title','placeholder'].forEach(a=>{if(e.hasAttribute(a))STATIC.push([e,a,e.getAttribute(a)])}))})();
function applyLang(l){LANG=l=='de'?'de':'en';document.documentElement.lang=LANG;$('lang').value=LANG;
 for(const[n,a,v]of STATIC){if(a)n.setAttribute(a,T(v));else n.nodeValue=v.trim()?v.replace(v.trim(),T(v)):v}
 document.body.classList.remove('wait')}
$('lang').onchange=async()=>{applyLang($('lang').value);await post('/api/lang',form({lang:LANG}));load();if(cal)drawCal();if(lt)drawLight();if(pg)drawPages(pg.secs);if(st)drawSet();drawTg()};
setTimeout(()=>document.body.classList.remove('wait'),2500);
function wxWhy(s){if(!s.hasCoords)return T('kein Standort');if(!s.online)return T('kein Internet');if(!s.timeOk)return T('Uhrzeit fehlt');
 if(!s.wxTry)return T('noch kein Abruf');return T('letzter Abruf {0}, Antwort {1}, zuletzt ok {2}',ago(s.wxTry),s.wxCode,ago(s.wxOk))}
function ago(t){if(!t)return T('noch nie');const d=new Date(t*1000);return d.toLocaleString(LANG=='de'?'de-DE':'en-GB',{dateStyle:'short',timeStyle:'short'})}
async function post(url,body){const r=await fetch(url,{method:'POST',body});return r.json().catch(()=>({}))}
let bootFw=null,lastUp=null,checkAsked=false;
async function load(){
 let s;try{s=await (await fetch('/api/status')).json()}catch(e){$('info').textContent=T('Keine Verbindung zur Wolke …');document.body.classList.remove('wait');return}
 if(s.lang&&!langSet){langSet=true;applyLang(s.lang);drawTg();if(pg)drawPages(pg.secs);if(st)drawSet();if(lt)drawLight();if(cal)drawCal()}   // lists drawn before the language was known
 $('info').innerHTML=T('WLAN {0} dBm · IP {1} · läuft seit {2} h {3} min',s.rssi,s.ip,Math.floor(s.uptime/3600),Math.floor(s.uptime%3600/60))+(s.reset?' ('+T('gestartet durch: {0}',T(s.reset))+')':'')+
  (s.temp!==null?' · '+T('Innen {0} °C',s.temp.toFixed(1)):'')+`<br>${T('Wetter:')} ${s.weather?'<span class=ok>ok</span>':'<span class=bad>'+T('fehlt')+'</span> ('+wxWhy(s)+')'} · ${T('Warnungen:')} ${s.ars?'<span class=ok>ok</span>':'<span class=bad>'+T('kein Regionalschlüssel')+'</span>'}`;
 // After an update or a restart the cloud runs again: load the page anew (new firmware, new page)
 if(bootFw===null)bootFw=s.fw;
 if(s.fw!==bootFw||(lastUp!==null&&s.uptime<lastUp)){location.reload();return}
 lastUp=s.uptime;
 $('fw').textContent=s.fw;const o=s.ota;
 // Not checked since the start (e.g. right after an update): ask GitHub now instead of waiting for the daily check
 if(!o.checked&&!checkAsked&&s.online&&o.phase=='idle'){checkAsked=true;post('/api/check')}
 $('latest').innerHTML=o.available?`<span class=new>${T('Neue Version {0} verfügbar',o.latest)}</span>`:
  (o.phase=='checking'||!o.checked&&checkAsked?T('Wird geprüft …'):o.latest==s.fw?T('Neueste Version auf GitHub: {0} – aktuell',o.latest):o.latest?T('Neueste Version auf GitHub: {0}',o.latest):T('Noch keine Version auf GitHub gefunden'))+
  '<br>'+T('Geprüft: {0}',ago(o.checked))+(o.error?` · <span class=bad>${T(o.error)}</span>`:'');
 $('notes').textContent=o.available?o.notes:'';
 const busy=['checking','downloading','uploading','restarting'].includes(o.phase);
 $('msg').innerHTML=o.message?`<span class=${o.phase=='failed'?'bad':'ok'}>${T(o.message)}</span>`:'';
 $('prog').hidden=!['downloading','uploading','restarting'].includes(o.phase);$('prog').value=o.percent;
 $('install').hidden=!o.available;$('install').disabled=busy;$('check').disabled=busy;$('upload').disabled=busy;
 if(cal&&s.cal&&s.cal.view!=cal.view&&s.cal.view=='off'){cal.view='off';drawViews()}
 if(s.light)showLight(s.light);
 const fmt=v=>v===null?T('kein Sensor'):(LANG=='de'?v.toFixed(1).replace('.',','):v.toFixed(1))+' °C';$('traw').textContent=fmt(s.tempRaw);$('tcor').textContent=fmt(s.temp);
 if(!tfilled){tfilled=true;$('toff').value=s.tempOffset}
 if(!filled){filled=true;if(s.hasCoords){$('lat').value=s.lat;$('lon').value=s.lon}$('ars').value=s.ars}
}
$('check').onclick=()=>post('/api/check').then(load);
$('install').onclick=()=>{if(confirm(T('Update jetzt installieren? Die Wolke startet danach neu.')))post('/api/install').then(load)};
$('restart').onclick=()=>{if(confirm(T('Wolke neu starten?')))post('/api/restart')};
$('save').onclick=async()=>{const f=new FormData();['lat','lon','ars'].forEach(k=>f.append(k,$(k).value.trim().replace(',','.')));
 const r=await post('/api/place',f);$('saved').textContent=r.ok?T('Gespeichert'):T(r.error||'Fehler');$('saved').className=r.ok?'ok':'bad';filled=false;load()};
$('upload').onclick=()=>{const file=$('file').files[0];if(!file)return;
 const f=new FormData();f.append('firmware',file);const x=new XMLHttpRequest();x.open('POST','/api/upload?size='+file.size);
 $('prog').hidden=false;x.upload.onprogress=e=>{$('prog').value=e.loaded*100/e.total};x.onloadend=load;x.send(f)};
// ---------- calibration ----------
const VIEWS=[['off','Aus'],['clock','Uhrzeit'],['date','Datum'],['moon','Mond'],['indoor','Raumtemperatur'],['white','Weiß'],['red','Rot'],['green','Grün'],['blue','Blau']];
let cal=null;const timers={};
function later(key,fn,ms=120){timers[key+'f']=fn;if(timers[key])return;timers[key]=setTimeout(()=>{timers[key]=null;timers[key+'f']()},ms)}   // at most one request per 120 ms, always the latest value
function form(o){const f=new FormData();for(const k in o)f.append(k,o[k]);return f}
function unsaved(d){return d?'<span class=new>'+T('Ungespeicherte Änderungen')+'</span> – '+T('ohne Speichern gehen sie beim Neustart verloren.'):T('Gespeichert.')}
function calState(dirty){$('calstate').innerHTML=unsaved(dirty)}
function sendPreview(){post('/api/cal/preview',form({view:cal.view,mask:cal.mask,level:cal.level})).then(r=>calState(r.dirty))}
function drawViews(){$('views').innerHTML='';VIEWS.forEach(([k,t])=>{const b=document.createElement('button');b.textContent=T(t);b.className=cal.view==k?'on':'';
 b.onclick=()=>{cal.view=k;drawViews();sendPreview()};$('views').append(b)})}
function drawSets(){$('calsets').innerHTML='';[T('Dunkel (Stufe {0})',cal.setLevels[0]),T('Hell (Stufe {0})',cal.setLevels[1])].forEach((t,i)=>{const b=document.createElement('button');
 b.textContent=t;b.className=cal.set==i?'on':'';b.onclick=async()=>{await post('/api/cal/set',form({set:i}));loadCal()};$('calsets').append(b)});
 [T('Stufe dunkel'),T('Stufe hell')].forEach((t,i)=>{const l=document.createElement('label');const n=document.createElement('input');n.type='number';n.min=1;n.max=255;n.value=cal.setLevels[i];n.style.width='5em';
  n.onchange=async()=>{const r=await post('/api/cal/setlevel',form({set:i,level:n.value}));$('cmderr').textContent=r.ok?'':T(r.error||'Fehler');loadCal()};l.append(t+' ',n);$('calsets').append(l)})}
function drawCal(){
 drawViews();drawSets();
 $('mods').innerHTML='';for(let p=0;p<4;p++){const l=document.createElement('label');const c=document.createElement('input');c.type='checkbox';c.checked=cal.mask>>p&1;
  c.onchange=()=>{cal.mask=c.checked?cal.mask|1<<p:cal.mask&~(1<<p);if(cal.view=='off')cal.view='white',drawViews();sendPreview()};l.append(c,' '+(p+1));$('mods').append(l)}
 $('lvl').value=cal.level;$('lvlv').textContent=cal.level;
 const g=$('gains');g.innerHTML='';
 cal.panels.forEach((v,p)=>{const h=document.createElement('b');h.textContent=T('Modul {0}',p+1);g.append(h);
  ['r','g','b'].forEach((ch,i)=>{const l=document.createElement('span');l.className=ch;l.textContent=ch.toUpperCase();l.style.textAlign='left';
   const r=document.createElement('input');r.type='range';r.min=0;r.max=255;r.value=v[i];const n=document.createElement('span');n.textContent=v[i];
   r.oninput=()=>{v[i]=+r.value;n.textContent=r.value;later('p'+p,()=>post('/api/cal/panel',form({place:p+1,r:v[0],g:v[1],b:v[2]})).then(x=>{calState(x.dirty);$('cmds').value=x.text||$('cmds').value}))};
   g.append(l,r,n)})});
 for(let i=0;i<4;i++){$('col'+i).value=cal.colours[i];$('col'+i+'v').textContent=hexRgb(cal.colours[i])}
 $('cmds').value=cal.text;drawPixels();calState(cal.dirty)}
let pxSel=null;   // [x,y] of the pixel on the sliders
function pxGains(){const m={};cal.text.split('\n').forEach(l=>{const v=l.trim().split(/\s+/);if(v[0]=='x'&&v.length==6)m[v[1]+' '+v[2]]=v.slice(3).map(Number)});return m}
function pxSetText(x,y,v){const l='x '+x+' '+y+' '+v.join(' '),re=new RegExp('^x '+x+' '+y+' .*$','m');   // keep cal.text in step with the sliders
 cal.text=re.test(cal.text)?cal.text.replace(re,l):cal.text.replace(/\n*$/,'\n')+l+'\n';$('cmds').value=cal.text}
function drawPixels(){
 const m=pxGains(),g=$('pxgrid');g.innerHTML='';const mods=[0,1,2,3].map(()=>{const d=document.createElement('div');g.append(d);return d});
 const list=Object.entries(m).filter(([k,v])=>v.join()!='255,255,255').sort((a,b)=>{const p=a[0].split(' ').map(Number),q=b[0].split(' ').map(Number);return p[1]-q[1]||p[0]-q[0]});
 $('pxcmds').value=list.map(([k,v])=>'x '+k+' '+v.join(' ')).join('\n');
 for(let y=0;y<8;y++)for(let x=0;x<32;x++){const c=document.createElement('div');const v=m[x+' '+y];
  if(v&&v.join()!='255,255,255')c.style.background=`rgb(${v[0]},${v[1]},${v[2]})`;
  c.className=cal.mark&&cal.mark[0]==x&&cal.mark[1]==y?'mk':pxSel&&pxSel[0]==x&&pxSel[1]==y?'sel':'';c.title='x '+x+' '+y;
  c.onclick=()=>pxPick(x,y);mods[x>>3].append(c)}
 drawPxSliders()}
function drawPxSliders(){const e=$('pxsl');e.innerHTML='';$('pxedit').hidden=!pxSel;if(!pxSel)return;
 const[x,y]=pxSel,v=(pxGains()[x+' '+y]||[255,255,255]).slice(),h=document.createElement('b');h.textContent=T('Pixel: Spalte {0}, Zeile {1}',x,y);e.append(h);
 ['r','g','b'].forEach((ch,i)=>{const l=document.createElement('span');l.className=ch;l.textContent=ch.toUpperCase();l.style.textAlign='left';
  const r=document.createElement('input');r.type='range';r.min=0;r.max=255;r.value=v[i];const n=document.createElement('span');n.textContent=v[i];
  r.oninput=()=>{v[i]=+r.value;n.textContent=r.value;pxSet(x,y,v)};e.append(l,r,n)})}
let pxBusy=false,pxNext=null;   // one slider request at a time, then the latest value: the cloud is never flooded
function pxSend(){if(pxBusy||!pxNext)return;const t=pxNext;pxNext=null;pxBusy=true;
 post('/api/cal/cmd',form({text:t})).then(r=>{calState(r.dirty);if(r.errors)$('cmderr').textContent=TE(r.errors)}).catch(()=>{}).finally(()=>{pxBusy=false;setTimeout(pxSend,60)})}
function pxSet(x,y,v){pxSetText(x,y,v);   // the pixel stays marked; it shows its colour steadily while it is adjusted
 const c=$('pxgrid').children[x>>3].children[y*8+(x&7)];c.style.background=v.join()=='255,255,255'?'':`rgb(${v[0]},${v[1]},${v[2]})`;
 const m=pxGains();$('pxcmds').value=Object.entries(m).filter(([k,w])=>w.join()!='255,255,255').sort((a,b)=>{const p=a[0].split(' ').map(Number),q=b[0].split(' ').map(Number);return p[1]-q[1]||p[0]-q[0]}).map(([k,w])=>'x '+k+' '+w.join(' ')).join('\n');
 pxNext='x '+x+' '+y+' '+v.join(' ');pxSend()}
async function pxPick(x,y){pxSel=[x,y];
 const r=await post('/api/cal/cmd',form({text:'x '+x+' '+y}));cal.mark=r.mark;if(r.view){cal.view=r.view;cal.mask=r.mask;drawViews();
  document.querySelectorAll('#mods input').forEach((c,p)=>c.checked=cal.mask>>p&1)}drawPixels()}
$('pxreset').onclick=()=>{if(pxSel){pxSet(pxSel[0],pxSel[1],[255,255,255]);drawPxSliders()}};
function hexRgb(h){return [1,3,5].map(i=>parseInt(h.substr(i,2),16)).join(' ')}
async function loadCal(){try{cal=await (await fetch('/api/cal')).json();drawCal()}catch(e){}}
$('lvl').oninput=()=>{cal.level=+$('lvl').value;$('lvlv').textContent=cal.level;if(cal.view=='off'){cal.view='white';drawViews()}later('lvl',sendPreview)};
for(let i=0;i<4;i++)$('col'+i).oninput=()=>{const v=$('col'+i).value;cal.colours[i]=v;$('col'+i+'v').textContent=hexRgb(v);
 later('c'+i,()=>post('/api/cal/colour',form({which:i,hex:v})).then(r=>calState(r.dirty)))};
$('coldef').onclick=async()=>{for(let i=0;i<4;i++)await post('/api/cal/colour',form({which:i,hex:cal.defaults[i]}));loadCal()};
$('pxunmark').onclick=async()=>{const r=await post('/api/cal/cmd',form({text:'x'}));cal.mark=r.mark;drawPixels()};
$('cmdgo').onclick=async()=>{const r=await post('/api/cal/cmd',form({text:$('cmds').value}));$('cmderr').textContent=TE(r.errors)||'';await loadCal();if(r.errors)$('cmderr').textContent=TE(r.errors)};
$('calsave').onclick=async()=>{const r=await post('/api/cal/save');if(!r.ok)$('calstate').innerHTML='<span class=bad>'+T('Speichern fehlgeschlagen')+'</span>';else calState(false)};
$('calrevert').onclick=async()=>{if(confirm(T('Alle ungespeicherten Änderungen verwerfen?'))){await post('/api/cal/revert');loadCal()}};
$('calreset').onclick=async()=>{if(confirm(T('Alle Module und Pixel auf 255 und Standardfarben setzen? Erst „Speichern“ macht das dauerhaft.'))){await post('/api/cal/reset');loadCal()}};
// ---------- brightness ----------
const STAGES=['Stufe 1 – dunkel','Stufe 2','Stufe 3','Stufe 4 – hell'];
let lt=null,ldrNow=0;
function ltState(dirty){$('lstate').innerHTML=unsaved(dirty)}
function showLight(l){ldrNow=l.ldr;$('ldrv').textContent=l.ldr;$('ldrbar').value=l.ldr;$('ldrmode').textContent=T(l.night?'(Nachtlicht)':'(Tag)');
 $('dlv').textContent=l.disp;$('hlv').textContent=l.halo;$('lvlnow').textContent=l.disp;markStage();if(lt&&l.dirty!=lt.dirty){lt.dirty=l.dirty;ltState(l.dirty)}}
function markStage(){if(!lt)return;const p=lt.pts,n=p.length;let a=0,b=0;   // highlight the stage(s) the sensor value is in now
 if(ldrNow>p[n-1][0])a=b=n-1;else for(let i=1;i<n;i++)if(ldrNow>p[i-1][0]&&ldrNow<=p[i][0]){a=i-1;b=i;break}
 document.querySelectorAll('#pts b').forEach((h,i)=>h.className=i==a||i==b?'new':'')}
function ltSend(){later('lt',async()=>{const o={nb:lt.nb,da:lt.da};lt.pts.forEach((p,i)=>{o['l'+i]=p[0];o['d'+i]=p[1];o['h'+i]=p[2]});
 const r=await post('/api/light',form(o));$('lerr').textContent=r.ok?'':T(r.error||'Fehler');if(r.ok){lt.dirty=r.dirty;ltState(r.dirty)}})}
function num(el,get,set){el.value=get();el.onchange=()=>{set(Math.max(0,Math.min(4095,Math.round(+el.value||0))));el.value=get();ltSend()}}
function drawLight(){
 const g=$('pts');g.innerHTML='';
 lt.pts.forEach((p,i)=>{const h=document.createElement('b');h.textContent=T(STAGES[i]);g.append(h);
  const l=document.createElement('span');l.textContent=T('Lichtwert');const d=document.createElement('div');d.className='ldr';d.style.gridColumn='2/4';
  const n=document.createElement('input');n.type='number';n.min=0;n.max=4095;num(n,()=>p[0],v=>{p[0]=v;markStage()});
  const b=document.createElement('button');b.className='sec';b.textContent=T('jetzt');b.title=T('aktuellen Wert des Lichtsensors übernehmen');
  b.onclick=()=>{p[0]=ldrNow;n.value=ldrNow;markStage();ltSend()};d.append(n,b);g.append(l,d);
  [['Anzeige',1],['Halo',2]].forEach(([t,k])=>{const s=document.createElement('span');s.textContent=T(t);
   const r=document.createElement('input');r.type='range';r.min=0;r.max=255;r.value=p[k];const v=document.createElement('span');v.className='v';v.textContent=p[k];
   r.oninput=()=>{p[k]=+r.value;v.textContent=r.value;ltSend()};g.append(s,r,v)})});
 num($('nb'),()=>lt.nb,v=>lt.nb=v);num($('da'),()=>lt.da,v=>lt.da=v);ltState(lt.dirty);$('lerr').textContent='';markStage()}
async function loadLight(){try{lt=await (await fetch('/api/light')).json();drawLight()}catch(e){}}
$('lsave').onclick=async()=>{const r=await post('/api/light/save');if(!r.ok)$('lstate').innerHTML='<span class=bad>'+T('Speichern fehlgeschlagen')+'</span>';else{lt.dirty=false;ltState(false)}};
$('lrevert').onclick=async()=>{await post('/api/light/revert');loadLight()};
$('ldef').onclick=async()=>{if(confirm(T('Alle Helligkeitswerte auf die Standardwerte setzen? Erst „Speichern“ macht das dauerhaft.'))){await post('/api/light/defaults');loadLight()}};
$('tsave').onclick=async()=>{const r=await post('/api/temp',form({offset:$('toff').value.trim().replace(',','.')}));
 $('tsaved').textContent=r.ok?T('Gespeichert'):T(r.error||'Fehler');$('tsaved').className=r.ok?'ok':'bad';tfilled=false;load()};
// ---------- seconds per page ----------
let pg=null;
async function loadPages(){try{pg=await (await fetch('/api/pages')).json();drawPages(pg.secs)}catch(e){}}
function drawPages(v){const g=$('pages');g.innerHTML='';pg.names.forEach((n,i)=>{const l=document.createElement('label');l.textContent=T(n);l.htmlFor='ps'+i;l.style.margin=0;
 const e=document.createElement('input');e.type='number';e.min=0;e.max=pg.max;e.id='ps'+i;e.value=v[i];const u=document.createElement('span');u.className='muted';u.textContent='s';g.append(l,e,u)})}
$('psave').onclick=async()=>{const o={};pg.names.forEach((n,i)=>o['s'+i]=$('ps'+i).value.trim());const r=await post('/api/pages',form(o));
 $('psaved').textContent=r.ok?T('Gespeichert'):T(r.error||'Fehler');$('psaved').className=r.ok?'ok':'bad';if(r.ok)loadPages()};
$('pdef').onclick=()=>{drawPages(pg.defaults);$('psaved').textContent=T('Standardwerte eingetragen – zum Übernehmen „Speichern“');$('psaved').className='muted'};
// ---------- further settings and fixed values ----------
let st=null;
// [title, keys, block]: each block is a box with its own save button in its tab; saving sends all values
const SN_GROUPS=[['Zeiten',['disp','welcome','pause'],'time'],['Überblenden',['fdisp','fpage','fhalo'],'time'],['',['incold','inhot','outcold','outhot'],'temp'],['',['msgpass','msgrep','cdmin','msgsecs'],'msg']];
const SC_GROUPS=[['',['night','text','cold','hot'],'col'],['Halo nach Wetter',['sun','clearn','partly','partlyn','cloudy','fog','rain','snow','thunder'],'col'],['Farbe',['msg'],'msg']];
function el(t,txt,cls){const e=document.createElement(t);if(txt!=null)e.textContent=txt;if(cls)e.className=cls;return e}
const blk=b=>document.querySelector(`.setblock[data-b="${b}"]`);
async function loadSet(){try{st=await (await fetch('/api/settings')).json();drawSet()}catch(e){}}
function drawSet(){const x=$('fixed');x.innerHTML='';document.querySelectorAll('.setblock .sets,.setblock .setcols').forEach(e=>e.innerHTML='');
 for(const[h,keys,b]of SN_GROUPS){const g=blk(b).querySelector('.sets');if(h)g.append(el('b',T(h)));for(const k of keys){const f=st.num.find(n=>n.key==k);if(!f)continue;
  const l=el('label',T(f.label));l.htmlFor='sn_'+k;l.style.margin=0;const e=el('input');e.type='number';e.min=f.min;e.max=f.max;e.id='sn_'+k;e.value=f.value;
  g.append(l,e,el('span',f.unit,'muted'))}}
 for(const[h,keys,b]of SC_GROUPS){const c=blk(b).querySelector('.setcols');if(h)c.append(el('b',T(h)));for(const k of keys){const f=st.col.find(n=>n.key==k);if(!f)continue;
  const e=el('input');e.type='color';e.id='sc_'+k;e.value=f.value;const v=el('span',hexRgb(e.value),'muted');v.id='scv_'+k;e.oninput=()=>v.textContent=hexRgb(e.value);
  const l=el('label',T(f.label));l.htmlFor='sc_'+k;l.style.margin=0;c.append(l,e,v)}}
 for(const[l,v]of st.info)x.append(el('span',T(l)),el('b',T(v)))}
document.querySelectorAll('.setblock').forEach(bl=>{const b=bl.dataset.b,out=bl.querySelector('.ssaved');
 bl.querySelector('.ssave').onclick=async()=>{const o={};st.num.forEach(f=>o[f.key]=$('sn_'+f.key).value.trim());st.col.forEach(f=>o[f.key]=$('sc_'+f.key).value);
  const r=await post('/api/settings',form(o)),f=r.field&&st.num.find(n=>n.key==r.field);
  out.textContent=r.ok?T('Gespeichert'):f?T(f.label)+': '+T('{0} bis {1}',f.min,f.max)+' '+f.unit:T(r.error||'Fehler');out.className=r.ok?'ok':'bad';if(r.ok)loadSet()};
 bl.querySelector('.sdef').onclick=()=>{   // defaults only for this box
  for(const[,keys,g]of SN_GROUPS)if(g==b)keys.forEach(k=>{const f=st.num.find(n=>n.key==k);if(f)$('sn_'+k).value=f.def});
  for(const[,keys,g]of SC_GROUPS)if(g==b)keys.forEach(k=>{const f=st.col.find(n=>n.key==k);if(f){$('sc_'+k).value=f.def;$('scv_'+k).textContent=hexRgb(f.def)}});
  out.textContent=T('Standardwerte eingetragen – zum Übernehmen „Speichern“');out.className='muted'}});
// ---------- Telegram ----------
let tg=null,tgFilled=false;
const TGHELP={de:`<p><b>Nachricht:</b> einfach Text an den Bot schicken. Er läuft bis 23:59 desselben Tages immer wieder auf der Wolke (Abstand unter „Nachrichten“), bis jemand dabei auf den Ring tippt; dann meldet der Bot „Gelesen“. Tippen, während sie gerade nicht läuft, zeigt sie sofort.</p>
<p><b>Zeitraum:</b> <code>/zeitraum 24.12. 18:00 - 26.12. 22:00 Frohe Weihnachten!</code><br>Der Text kommt in diesem Zeitraum als eigene Seite zwischen Uhrzeit und Wetter (Durchläufe und Dauer unter „Nachrichten“). Ohne Uhrzeit gilt der ganze Tag, ein Datum allein nur dieser Tag. Jahr nur, wenn nötig: <code>24.12.2027</code>.</p>
<p><b>Countdown:</b> <code>/countdown 24.12. 18:00 Weihnachten | Frohe Weihnachten!</code><br>Zeigt etwa einmal pro Stunde „Weihnachten: noch 10 Tage“, am letzten Tag Stunden und Minuten, in der letzten Stunde alle 10 Minuten, in den letzten 10 Minuten jede Minute. In der letzten Minute zählen die Sekunden herunter, bei null läuft der Gruß hinter dem <code>|</code> etwa eine Minute lang mit Feuerwerk (ohne Gruß der Name). Tippen beendet ihn früher. Am 31.12. um Mitternacht übernimmt die eingebaute Silvester-Show.</p>
<p><code>/liste</code> zeigt alles mit Nummer, <code>/loeschen 2</code> löscht Nummer 2, <code>/loeschen alle</code> alles. <code>/hilfe</code> erklärt es im Chat.</p>
<p>Emojis kann die Matrix nicht anzeigen, sie fallen weg. Antworten des Bots kommen erst beim nächsten Abruf, also bis zu 10 Minuten später.</p>`,
en:`<p><b>Message:</b> just send text to the bot. It scrolls on the cloud again and again until 23:59 that day (interval under “Messages”) until someone taps the ring while it runs; then the bot reports “Read”. A tap while it does not run shows it at once.</p>
<p><b>Period:</b> <code>/period 24.12. 18:00 - 26.12. 22:00 Merry Christmas!</code><br>The text appears as its own page between clock and weather during this period (run-throughs and time under “Messages”). Without a time the whole day counts, a single date means only that day. Add the year only when needed: <code>24.12.2027</code>. <code>/zeitraum</code> works too.</p>
<p><b>Countdown:</b> <code>/countdown 24.12. 18:00 Christmas | Merry Christmas!</code><br>Shows “Christmas: 10 days to go” about once an hour, hours and minutes on the last day, every 10 minutes in the last hour, every minute in the last 10 minutes. In the last minute the seconds count down; at zero the greeting after the <code>|</code> runs with fireworks for about a minute (without a greeting, the name). A tap ends it earlier. At midnight on 31 Dec the built-in New Year show takes over.</p>
<p><code>/list</code> shows everything with numbers, <code>/delete 2</code> deletes number 2, <code>/delete all</code> everything. <code>/help</code> explains it in the chat.</p>
<p>The matrix cannot show emojis, they are left out. The bot's replies only come with the next check, so up to 10 minutes later.</p>`};
async function loadTg(){try{tg=await (await fetch('/api/tg')).json();drawTg()}catch(e){}}
function tgRow(id,name){const d=el('div',null,'tgrow'),a=el('input'),b=el('input'),x=el('button','✕','sec');
 a.type=b.type='text';a.inputMode='numeric';a.placeholder='123456789';a.value=id||'';a.className='tgid';
 b.placeholder=T('Präfix, z. B. Oma');b.value=name||'';b.maxLength=23;b.className='tgname';x.title=T('Entfernen');x.onclick=()=>d.remove();
 d.append(a,b,x);$('tgrows').append(d);return d}
function tgChats(){const o={chats:''},ids=[];let i=0;
 for(const d of $('tgrows').children){const id=d.querySelector('.tgid').value.trim();if(!id)continue;ids.push(id);o['name'+i++]=d.querySelector('.tgname').value.trim()}
 o.chats=ids.join(',');return o}
function tgMsg(t,ok){$('tgsaved').textContent=t;$('tgsaved').className=ok?'ok':'bad'}
function drawTg(){if(!tg)return;const s=tg,st=$('tgstate');st.innerHTML='';
 st.append(s.hasToken?el('span',s.bot?T('Bot @{0}',s.bot):T('Token gespeichert'),'ok'):el('span',T('Kein Token'),'bad'));
 if(s.hasToken)st.append(' · '+(s.tried?T('letzter Abruf {0}, Antwort {1}, zuletzt ok {2}',ago(s.tried),s.code==401?T('Antwort 401: Token falsch'):s.code,ago(s.okAt)):T('noch kein Abruf')));
 $('tgtok').placeholder=s.hasToken?T('gespeichert – leer lassen, um es zu behalten'):'123456789:AAH…';$('tgclear').hidden=!s.hasToken;
 if(!tgFilled){tgFilled=true;$('tgrows').innerHTML='';s.chats.forEach((c,i)=>{let n=s.names[i]||'';
  if(!s.namesSet){const m=s.msgs.find(x=>x.chat==c&&x.from);n=m?m.from:''}tgRow(c,n)})}
 const u=$('tgunk');u.innerHTML='';if(s.unknown){const b=el('button',T('Freigeben'),'sec');b.style.margin='0 0 0 .5rem';
  b.onclick=()=>{tgRow(s.unknown.id,s.unknown.name);$('tgsave').onclick()};
  u.append(el('span',T('{0} ({1}) hat geschrieben, ist aber nicht freigegeben:',s.unknown.name||'?',s.unknown.id)),b)}
 const m=$('tgmsgs');m.innerHTML='';if(!s.msgs.length)m.append(el('span',T('Nichts gespeichert.'),'muted'));
 for(const x of s.msgs){const w=x.type==1?T('wartet auf Tippen'):x.type==2?T('{0} bis {1}',fmtTs(x.start),fmtTs(x.end)):T('Countdown bis {0}',fmtTs(x.end));
  const d=el('span');d.append(el('b',x.num+' · '),w+(x.from?' · '+T('von {0}',x.from):''),el('br'),x.text);d.style.fontWeight='normal';
  const b=el('button',T('Löschen'),'sec');b.style.margin='0';b.onclick=async()=>{await post('/api/tg/del',form({num:x.num}));loadTg()};m.append(d,b)}
 $('tghelp').innerHTML=TGHELP[LANG]}
function fmtTs(t){return new Date(t*1000).toLocaleString(LANG=='de'?'de-DE':'en-GB',{day:'numeric',month:'numeric',hour:'2-digit',minute:'2-digit'})}
$('tgadd').onclick=()=>tgRow('','').querySelector('input').focus();
$('tgsave').onclick=async()=>{const o=tgChats(),t=$('tgtok').value.trim();if(t)o.token=t;
 const r=await post('/api/tg',form(o));tgMsg(r.ok?T('Gespeichert'):T(r.error||'Fehler'),r.ok);if(r.ok){$('tgtok').value='';tgFilled=false}loadTg()};
$('tgpoll').onclick=async()=>{await post('/api/tg/poll');tgMsg(T('Jetzt abrufen')+' …',true);setTimeout(loadTg,8000)};
$('tgclear').onclick=async()=>{if(confirm(T('Token wirklich löschen? Die Wolke bekommt dann keine Nachrichten mehr.'))){const r=await post('/api/tg',form(Object.assign(tgChats(),{clear:1})));tgMsg(r.ok?T('Gespeichert'):T(r.error||'Fehler'),r.ok);loadTg()}};
// ---------- tabs (the address keeps the tab, e.g. #cal, so a reload stays there) ----------
const TABS=[...document.querySelectorAll('#tabs button')].map(b=>b.dataset.t);
function showTab(t){if(!TABS.includes(t))t='main';document.querySelectorAll('section').forEach(e=>e.hidden=(e.dataset.tab||'main')!=t);
 document.querySelectorAll('#tabs button').forEach(b=>b.className=b.dataset.t==t?'on':'');
 history.replaceState(null,'',t=='main'?location.pathname:'#'+t);
 if(t!='cal'&&cal&&cal.view!='off'){cal.view='off';drawViews();sendPreview()}}   // leaving the calibration ends its preview
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>showTab(b.dataset.t));
showTab(location.hash.slice(1));
// The status brings the language; the lists are drawn only after it, so they never show up in the wrong language
load().finally(()=>{loadPages();loadTg();loadSet();loadLight();loadCal();setInterval(load,2000);setInterval(loadTg,15000)});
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
  doc["lang"] = lang;
  doc["ip"] = netIp();
  doc["rssi"] = netRssi();
  doc["uptime"] = millis() / 1000;
  switch (esp_reset_reason()) {                       // why the cloud last started: shows crashes and power dips
    case ESP_RST_POWERON:  doc["reset"] = "Einschalten"; break;
    case ESP_RST_SW:       doc["reset"] = "Neustart"; break;
    case ESP_RST_PANIC:    doc["reset"] = "Absturz"; break;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: doc["reset"] = "Watchdog (hing fest)"; break;
    case ESP_RST_BROWNOUT: doc["reset"] = "Spannungseinbruch"; break;
    default:               doc["reset"] = "anderer Grund"; break;
  }
  if (tempValid()) { doc["temp"] = tempC(); doc["tempRaw"] = serialized(String(tempRawC(), 2)); }
  else { doc["temp"] = nullptr; doc["tempRaw"] = nullptr; }
  doc["tempOffset"] = serialized(String(tempOffset(), 1));
  const Place& p = place();
  doc["hasCoords"] = p.hasCoords;
  if (p.hasCoords) { doc["lat"] = serialized(String(p.lat, 4)); doc["lon"] = serialized(String(p.lon, 4)); }
  doc["ars"] = p.ars;
  Weather wx;
  doc["weather"] = weatherGet(wx);
  WeatherDiag wd = weatherDiag();                      // why the weather is missing
  doc["wxCode"] = wd.code;
  doc["wxTry"] = (uint32_t)wd.lastTry;
  doc["wxOk"] = (uint32_t)wd.lastOk;
  doc["timeOk"] = timeValid();
  doc["online"] = netOnline();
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
  JsonObject l = doc["light"].to<JsonObject>();
  l["ldr"] = ldr();
  l["night"] = night();
  l["disp"] = displayLevel();
  l["halo"] = haloLevel();
  l["dirty"] = lightDirty();
  JsonObject c = doc["cal"].to<JsonObject>();
  c["view"] = calViewName(calView());
  c["dirty"] = calDirty();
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

// ---------- seconds per page ----------
static void handlePagesGet() {
  JsonDocument doc;
  JsonArray n = doc["names"].to<JsonArray>(), s = doc["secs"].to<JsonArray>(), d = doc["defaults"].to<JsonArray>();
  for (uint8_t i = 0; i < PAGE_COUNT; i++) { n.add(PAGE_NAMES[i]); s.add(pageSecs()[i]); d.add(PAGE_SECS_DEFAULT[i]); }
  doc["max"] = PAGE_SECS_MAX;
  sendJson(doc);
}

static void handlePagesSet() {
  uint8_t s[PAGE_COUNT];
  for (uint8_t i = 0; i < PAGE_COUNT; i++) {
    String a = server.arg(String("s") + i);
    a.trim();
    char* end;
    long v = strtol(a.c_str(), &end, 10);
    if (!a.length() || *end || v < 0 || v > PAGE_SECS_MAX) return sendResult(false, "Sekunden 0 bis 60, ganze Zahlen");
    s[i] = v;
  }
  bool ok = pageSecsSet(s);
  sendResult(ok, ok ? nullptr : "Flash-Fehler");
}

// ---------- further settings and fixed values ----------
static void hex(char* out, RGB c);
static bool parseHex(const String& h, RGB& c);

static void handleSettingsGet() {
  JsonDocument doc;
  char h[8];
  JsonArray n = doc["num"].to<JsonArray>();
  for (uint8_t i = 0; i < SN_COUNT; i++) {
    JsonObject o = n.add<JsonObject>();
    o["key"] = SET_NUM[i].key; o["label"] = SET_NUM[i].label; o["unit"] = SET_NUM[i].unit;
    o["min"] = SET_NUM[i].min; o["max"] = SET_NUM[i].max; o["def"] = SET_NUM[i].def; o["value"] = setNum((SetNum)i);
  }
  JsonArray c = doc["col"].to<JsonArray>();
  for (uint8_t i = 0; i < SC_COUNT; i++) {
    JsonObject o = c.add<JsonObject>();
    o["key"] = SET_COL[i].key; o["label"] = SET_COL[i].label;
    hex(h, setCol((SetCol)i)); o["value"] = h;
    hex(h, SET_COL[i].def); o["def"] = h;
  }
  // Fixed values (config.h), German labels; the page translates labels and the words "an" and "täglich"
  JsonArray f = doc["info"].to<JsonArray>();
  char v[48];
  auto add = [&](const char* label, const char* value) { JsonArray a = f.add<JsonArray>(); a.add(label); a.add(value); };
  snprintf(v, sizeof v, "%d", WARN_INTERRUPT_LEVEL);                  add("Warnungen unterbrechen die Anzeige ab Stufe", v);
  snprintf(v, sizeof v, "%d", WARN_SCROLL_PASSES);                    add("Durchläufe einer Warnung", v);
  snprintf(v, sizeof v, "%d / 255", WARN_HALO_AWAY);                  add("Halo bei Warnung, wenn niemand da ist", v);
  add("Warnquellen", "DWD, MoWaS");
  snprintf(v, sizeof v, "%lu min", WARN_INTERVAL_MS / 60000UL);       add("Warnungen abrufen alle", v);
  snprintf(v, sizeof v, "%lu min", WEATHER_INTERVAL_MS / 60000UL);    add("Wetter abrufen alle", v);
  snprintf(v, sizeof v, "%lu min", TG_POLL_MS / 60000UL);             add("Telegram abrufen alle", v);
  add("Ungelesene Nachricht verfällt", "23:59");
  add("Silvester-Countdown", "an");
  add("Update-Prüfung", "täglich");
  snprintf(v, sizeof v, "%u mA", MAX_MA);                             add("Stromgrenze", v);
  add("Zeitzone", TZ_INFO);
  add("WLAN-Hotspot", AP_NAME);
  snprintf(v, sizeof v, "%lu min", WIFI_PORTAL_AFTER_MS / 60000UL);   add("Hotspot öffnet ohne WLAN nach", v);
  snprintf(v, sizeof v, "%s.local", HOSTNAME);                        add("Name im Netz", v);
  snprintf(v, sizeof v, "%u ms", TAP_MAX_MS);                         add("Tippen: kürzer als", v);
  snprintf(v, sizeof v, "%u ms", DOUBLE_TAP_GAP_MS);                  add("Doppeltippen: zweites Tippen innerhalb", v);
  snprintf(v, sizeof v, "%u s", HOLD_PAUSE_MS / 1000);                add("Halten für Pause", v);
  snprintf(v, sizeof v, "%u s", HOLD_INFO_MS / 1000);                 add("Halten für Info", v);
  sendJson(doc);
}

static void handleSettingsSet() {
  int16_t n[SN_COUNT];
  RGB c[SC_COUNT];
  for (uint8_t i = 0; i < SN_COUNT; i++) {
    String a = server.arg(SET_NUM[i].key);
    a.trim();
    char* end;
    long v = strtol(a.c_str(), &end, 10);
    if (!a.length() || *end || v < SET_NUM[i].min || v > SET_NUM[i].max) {
      JsonDocument doc;
      doc["ok"] = false; doc["error"] = "Wert ungültig"; doc["field"] = SET_NUM[i].key;
      return sendJson(doc, 400);
    }
    n[i] = v;
  }
  for (uint8_t i = 0; i < SC_COUNT; i++)
    if (!parseHex(server.arg(SET_COL[i].key), c[i])) return sendResult(false, "Farbe ungültig");
  const char* err = nullptr;
  bool ok = settingsSet(n, c, err);
  sendResult(ok, err);
}

// ---------- Telegram ----------
static void handleTgGet() {                          // never contains the token
  TgStatus s = tgStatus();
  JsonDocument doc;
  doc["hasToken"] = s.hasToken;
  doc["bot"] = s.bot;
  doc["tried"] = (uint32_t)s.tried;
  doc["okAt"] = (uint32_t)s.ok;
  doc["code"] = s.code;
  JsonArray c = doc["chats"].to<JsonArray>();
  for (uint8_t i = 0; i < s.nChats; i++) c.add(String((long long)s.chats[i]));   // as text: JavaScript numbers lose digits
  doc["namesSet"] = s.namesSet;
  JsonArray nm = doc["names"].to<JsonArray>();
  for (uint8_t i = 0; i < s.nChats; i++) nm.add(s.names[i]);
  if (s.unknownId) {
    JsonObject u = doc["unknown"].to<JsonObject>();
    u["id"] = String((long long)s.unknownId);
    u["name"] = s.unknownName;
  }
  JsonArray m = doc["msgs"].to<JsonArray>();
  TgMsg list[TG_MAX_MSGS];
  uint8_t n = tgMessages(list);
  for (uint8_t i = 0; i < n; i++) {
    JsonObject o = m.add<JsonObject>();
    o["num"] = list[i].num; o["type"] = list[i].type;
    o["start"] = list[i].start; o["end"] = list[i].end;
    o["from"] = list[i].from; o["text"] = list[i].text;
    o["chat"] = String((long long)list[i].chat);
  }
  sendJson(doc);
}

static void handleTgSet() {
  if (server.hasArg("chats")) {
    String c = server.arg("chats"), nm[TG_MAX_CHATS];
    const char* np[TG_MAX_CHATS];
    for (uint8_t i = 0; i < TG_MAX_CHATS; i++) { nm[i] = server.arg("name" + String(i)); np[i] = nm[i].c_str(); }
    if (!tgSetChats(c.c_str(), np, TG_MAX_CHATS)) return sendResult(false, "Chat-IDs: Zahlen, mit Komma getrennt (höchstens 6)");
  }
  if (server.hasArg("clear")) { tgSetToken(""); return sendResult(true); }
  String t = server.arg("token");
  t.trim();
  if (t.length() && !tgSetToken(t.c_str())) return sendResult(false, "Token sieht nicht richtig aus (Zahl:Zeichenfolge von @BotFather)");
  sendResult(true);
}

// ---------- brightness ----------
static void lightReply(bool ok = true, const char* error = nullptr) {
  JsonDocument doc;
  doc["ok"] = ok;
  if (error) doc["error"] = error;
  doc["dirty"] = lightDirty();
  sendJson(doc, ok ? 200 : 400);
}

static void handleLightGet() {
  const LightCfg& c = lightCfg();
  JsonDocument doc;
  doc["nb"] = c.nightBelow;
  doc["da"] = c.dayAbove;
  doc["dirty"] = lightDirty();
  JsonArray pts = doc["pts"].to<JsonArray>();
  for (const LightPoint& p : c.pt) {
    JsonArray a = pts.add<JsonArray>();
    a.add(p.ldr); a.add(p.disp); a.add(p.halo);
  }
  sendJson(doc);
}

static void handleLightSet() {
  LightCfg c = lightCfg();
  auto arg = [](const String& k, long lo, long hi, long& v) {
    if (!server.hasArg(k)) return true;                // missing: keep the current value
    String s = server.arg(k);
    char* end;
    v = strtol(s.c_str(), &end, 10);
    return s.length() && !*end && v >= lo && v <= hi;
  };
  long v;
  v = c.nightBelow; if (!arg("nb", 0, 4095, v)) return lightReply(false, "Lichtwerte 0 bis 4095"); c.nightBelow = v;
  v = c.dayAbove;   if (!arg("da", 0, 4095, v)) return lightReply(false, "Lichtwerte 0 bis 4095"); c.dayAbove = v;
  for (uint8_t i = 0; i < LIGHT_POINTS; i++) {
    LightPoint& p = c.pt[i];
    v = p.ldr;  if (!arg(String("l") + i, 0, 4095, v)) return lightReply(false, "Lichtwerte 0 bis 4095"); p.ldr = v;
    v = p.disp; if (!arg(String("d") + i, 0, 255, v))  return lightReply(false, "Helligkeit 0 bis 255");  p.disp = v;
    v = p.halo; if (!arg(String("h") + i, 0, 255, v))  return lightReply(false, "Helligkeit 0 bis 255");  p.halo = v;
  }
  const char* err = nullptr;
  if (!lightSet(c, err)) return lightReply(false, err);
  lightReply();
}

// ---------- calibration ----------
static void hex(char* out, RGB c) { snprintf(out, 8, "#%02x%02x%02x", c.r, c.g, c.b); }

static bool parseHex(const String& h, RGB& c) {
  if (h.length() != 7 || h[0] != '#') return false;
  char* end;
  uint32_t v = strtoul(h.c_str() + 1, &end, 16);
  if (*end) return false;
  c = { uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v) };
  return true;
}

static void calReply(bool ok = true, const char* error = nullptr, bool withText = false) {
  calKeepAlive();
  JsonDocument doc;
  doc["ok"] = ok;
  if (error) doc["error"] = error;
  doc["dirty"] = calDirty();
  if (withText) doc["text"] = calExport();
  sendJson(doc, ok ? 200 : 400);
}

static void handleCalGet() {
  calKeepAlive();
  JsonDocument doc;
  doc["view"] = calViewName(calView());
  doc["mask"] = calPlaceMask();
  doc["level"] = calLevel();
  doc["dirty"] = calDirty();
  doc["set"] = calSet();
  JsonArray lv = doc["setLevels"].to<JsonArray>();
  lv.add(calSetLevel(0)); lv.add(calSetLevel(1));
  JsonArray panels = doc["panels"].to<JsonArray>();
  for (uint8_t p = 0; p < MODULES; p++) {
    RGB g = calPanel(p);
    JsonArray a = panels.add<JsonArray>();
    a.add(g.r); a.add(g.g); a.add(g.b);
  }
  char h[8];
  JsonArray cols = doc["colours"].to<JsonArray>();
  for (RGB c : { C_CLOCK, C_DATE, C_MOON, C_INDOOR }) { hex(h, c); cols.add(h); }
  JsonArray defs = doc["defaults"].to<JsonArray>();
  for (RGB c : { DEF_CLOCK, DEF_DATE, DEF_MOON, DEF_INDOOR }) { hex(h, c); defs.add(h); }
  doc["text"] = calExport();
  uint8_t mx, my;
  if (calMarked(mx, my)) { JsonArray m = doc["mark"].to<JsonArray>(); m.add(mx); m.add(my); }
  sendJson(doc);
}

static void handleCalPreview() {
  int level = server.arg("level").toInt();
  calPreview(calViewFromName(server.arg("view").c_str()), server.arg("mask").toInt(), constrain(level, 1, 255));
  calReply();
}

static void handleCalSet() {                         // choose the dark or bright set; the preview follows its level
  uint8_t s = server.arg("set").toInt() ? 1 : 0;
  calSelectSet(s);
  calPreview(calView() == CV_OFF ? CV_WHITE : calView(), calPlaceMask(), calSetLevel(s));
  calReply();
}

static void handleCalSetLevel() {                    // display level of the dark or bright set
  uint8_t s = server.arg("set").toInt() ? 1 : 0;
  int lv = server.arg("level").toInt();
  if (lv < 1 || lv > 255 || !calSetSetLevel(s, lv)) return calReply(false, "Dunkel muss kleiner als Hell sein");
  if (calSet() == s && calView() != CV_OFF) calPreview(calView(), calPlaceMask(), lv);
  calReply();
}

static void handleCalPanel() {
  int p = server.arg("place").toInt();
  int r = server.arg("r").toInt(), g = server.arg("g").toInt(), b = server.arg("b").toInt();
  if (p < 1 || p > MODULES) return calReply(false, "Modul 1 bis 4");
  calSetPanel(p - 1, { uint8_t(constrain(r, 0, 255)), uint8_t(constrain(g, 0, 255)), uint8_t(constrain(b, 0, 255)) });
  calReply(true, nullptr, true);
}

static void handleCalColour() {
  int which = server.arg("which").toInt();
  RGB c;
  if (which < 0 || which > 3 || !parseHex(server.arg("hex"), c)) return calReply(false, "Farbe ungültig");
  calSetColour(which, c);
  calReply();
}

static void handleCalCmd() {
  String errors;
  uint16_t n = calCommands(server.arg("text").c_str(), errors);
  calKeepAlive();
  JsonDocument doc;
  uint8_t mx, my;
  if (calMarked(mx, my)) {                             // a marked pixel blinks in the preview: make sure it is on
    calPreview(calView() == CV_OFF ? CV_WHITE : calView(), calPlaceMask() | (1 << (mx / 8)), calLevel());
    JsonArray m = doc["mark"].to<JsonArray>(); m.add(mx); m.add(my);
    doc["view"] = calViewName(calView());
    doc["mask"] = calPlaceMask();
  }
  doc["ok"] = errors.length() == 0;
  doc["applied"] = n;
  doc["errors"] = errors;
  doc["dirty"] = calDirty();
  sendJson(doc);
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
  loadLang();
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/place", HTTP_POST, handlePlace);
  server.on("/api/check", HTTP_POST, [] { otaCheckNow(); sendResult(true); });
  server.on("/api/install", HTTP_POST, [] {
    bool ok = otaInstallNow();
    sendResult(ok, ok ? nullptr : "Kein Update verfügbar oder es läuft schon eines");
  });
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
  server.on("/api/temp", HTTP_POST, [] {
    String s = server.arg("offset");
    s.trim();
    char* end;
    float c = strtof(s.c_str(), &end);
    if (!s.length() || *end || fabsf(c) > TEMP_OFFSET_MAX) return sendResult(false, "Korrektur -10 bis 10 °C");
    bool ok = tempSetOffset(c);
    sendResult(ok, ok ? nullptr : "Flash-Fehler");
  });
  server.on("/api/lang", HTTP_POST, [] {
    String l = server.arg("lang");
    if (l != "de" && l != "en") return sendResult(false, "de oder en");
    strlcpy(lang, l.c_str(), sizeof lang);
    Preferences prefs;
    bool ok = prefs.begin("web", false) && prefs.putString("lang", lang) > 0;
    prefs.end();
    sendResult(ok, ok ? nullptr : "Flash-Fehler");
  });
  server.on("/api/pages", HTTP_GET, handlePagesGet);
  server.on("/api/pages", HTTP_POST, handlePagesSet);
  server.on("/api/settings", HTTP_GET, handleSettingsGet);
  server.on("/api/settings", HTTP_POST, handleSettingsSet);
  server.on("/api/tg", HTTP_GET, handleTgGet);
  server.on("/api/tg", HTTP_POST, handleTgSet);
  server.on("/api/tg/poll", HTTP_POST, [] { tgPollNow(); sendResult(true); });
  server.on("/api/tg/del", HTTP_POST, [] { bool ok = tgDelete(server.arg("num").toInt()); sendResult(ok, ok ? nullptr : "Nummer unbekannt"); });
  server.on("/api/light", HTTP_GET, handleLightGet);
  server.on("/api/light", HTTP_POST, handleLightSet);
  server.on("/api/light/save", HTTP_POST, [] { bool ok = lightSave(); lightReply(ok, ok ? nullptr : "Flash-Fehler"); });
  server.on("/api/light/revert", HTTP_POST, [] { lightRevert(); lightReply(); });
  server.on("/api/light/defaults", HTTP_POST, [] { const char* err = nullptr; lightSet(lightDefaults(), err); lightReply(); });
  server.on("/api/cal", HTTP_GET, handleCalGet);
  server.on("/api/cal/preview", HTTP_POST, handleCalPreview);
  server.on("/api/cal/panel", HTTP_POST, handleCalPanel);
  server.on("/api/cal/set", HTTP_POST, handleCalSet);
  server.on("/api/cal/setlevel", HTTP_POST, handleCalSetLevel);
  server.on("/api/cal/colour", HTTP_POST, handleCalColour);
  server.on("/api/cal/cmd", HTTP_POST, handleCalCmd);
  server.on("/api/cal/save", HTTP_POST, [] { bool ok = calSave(); calReply(ok, ok ? nullptr : "Flash-Fehler"); });
  server.on("/api/cal/revert", HTTP_POST, [] { calRevert(); calReply(); });
  server.on("/api/cal/reset", HTTP_POST, [] { calReset(); calReply(); });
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
