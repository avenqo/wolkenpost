# Wolkenpost – Bedienungsanleitung

Stand: Version 0.2.17

Die Wolkenpost ist eine leuchtende Wolke für die Wand. Sie zeigt die Uhrzeit, das Datum, das Wetter und die
Temperatur im Raum. Bei Unwetter oder anderen amtlichen Warnungen meldet sie sich von selbst. Ein Lichtkranz rund um
die Wolke, der **Halo**, zeigt mit seiner Farbe das Wetter an.

Die Wolke braucht keine Pflege. Sie stellt sich selbst ein und holt sich Uhrzeit, Wetter und Warnungen aus dem Internet.

---

## 1. Aufhängen und einschalten

1. Die Wolke an den zwei Schrauben in der Wand einhängen.
2. Das Netzteil in die Steckdose stecken. Die Wolke hat keinen Schalter, sie startet sofort.
3. Beim ersten Start muss die Wolke einmal mit dem WLAN verbunden werden (siehe Abschnitt 2).

Ein Netzteil liegt nicht bei. Empfohlen wird ein Netzteil mit 5 Volt und mindestens 2 A.

---

## 2. Mit dem WLAN verbinden (nur einmal nötig)

Wenn die Wolke noch kein WLAN kennt, läuft über die Anzeige der Text
**„WLAN einrichten: mit dem Handy ins WLAN "Wolke-Setup"“**.

So geht es:

1. Am Handy die WLAN-Einstellungen öffnen.
2. Das WLAN **Wolke-Setup** auswählen. Ein Passwort ist nicht nötig.
3. Nach ein paar Sekunden öffnet sich von selbst eine Seite „Wolkenpost“.
   Falls nicht: im Browser die Adresse **192.168.4.1** eingeben.
4. Auf **Configure WiFi** tippen.
5. Das eigene WLAN aus der Liste wählen, das WLAN-Passwort eingeben und auf **Save** tippen.
6. Fertig. Die Wolke verbindet sich, und das Handy wechselt wieder in das gewohnte WLAN.

Kurz danach läuft zweimal die **Adresse der Wolke** über die Anzeige, zum Beispiel „IP 192.168.178.42“.
Diese Zahl am besten aufschreiben. Man braucht sie für die Einstellungsseite (Abschnitt 7).

**Neuer Router oder neues WLAN-Passwort?** Kein Problem. Findet die Wolke ihr WLAN drei Minuten lang nicht, öffnet sie
von selbst wieder das WLAN „Wolke-Setup“ für fünf Minuten. Dann einfach die Schritte oben wiederholen.
Danach versucht sie es wieder mit dem alten WLAN, und das Spiel beginnt von vorn, bis es klappt.

---

## 3. Was die Wolke anzeigt

Die Anzeige wechselt von selbst alle paar Sekunden:

| Anzeige | Beispiel | Was es bedeutet |
| --- | --- | --- |
| Uhrzeit | 14:35 | Stellt sich selbst, auch Sommer- und Winterzeit |
| Datum | Mo 21.12. | Wochentag und Datum |
| Wetter | ☀ 3° | Ein kleines Bild für das Wetter draußen und die Temperatur, danach die tiefste und höchste Temperatur des Tages |
| Raumtemperatur | 21,5° | Die Temperatur im Zimmer |
| Mond | 🌓 | Nur abends und nachts: wie der Mond gerade aussieht |

Farben bei Temperaturen: Draußen heißt **blau** unter 0 Grad und **orange** über 25 Grad. Bei der tiefsten und
höchsten Temperatur des Tages ist die tiefste immer blau und die höchste immer orange. Im Zimmer heißt **blau** unter
18 Grad und **orange** über 24 Grad.

Steht statt der Uhrzeit **--:--** da, hat die Wolke noch keine Internetverbindung. Das gibt sich meist nach kurzer Zeit
von selbst. Wenn nicht, siehe Abschnitt 8.

### Wann die Anzeige leuchtet

- Die Wolke merkt, wenn jemand im Raum ist. Dann geht die Anzeige sanft an.
- Ist **10 Minuten** niemand da, geht sie sanft aus. Das spart Strom und stört nicht.
- Es ist also normal, dass die Wolke dunkel ist, wenn niemand vorbeigeht.
- Die Helligkeit passt sich dem Raumlicht an: Je heller der Raum, desto heller leuchten Anzeige und Halo.
  Im Dunkeln leuchtet die Anzeige nur ganz schwach. Der Halo zeigt dann weiter die Farbe des Wetters, nur ganz schwach.
  Geht die Anzeige im Dunkeln aus, wird der Halo zu einem sanften, warmen Nachtlicht.
  Wem es zu hell oder zu dunkel ist, kann das auf der Einstellungsseite ändern (Abschnitt 7).

### Besondere Meldungen

- **Nachrichten** – Familie und Freunde können der Wolke über Telegram schreiben. Eine neue Nachricht läuft in Grün
  zweimal (einstellbar) als Laufschrift mit dem Namen davor („Oma: …“), und der Halo „atmet“ grün dazu. Danach kommt sie alle paar Minuten
  wieder (einstellbar, anfangs 5 Minuten), bis man **auf den Ring tippt, während sie läuft**; dann erfährt der Absender, dass sie gelesen wurde.
  Tippt man, während sie gerade nicht läuft, kommt sie sofort. Um 23:59 Uhr verschwindet sie, auch ohne Tippen.
  Zweimal schnell antippen zeigt die letzte gelesene Nachricht noch einmal. Wie man schreibt, steht gleich unten.
- **Termine und Countdowns** – zu besonderen Zeiten erscheint zwischen Uhrzeit und Wetter ein kurzer Text, zum Beispiel
  „Frohe Weihnachten!“. Ab und zu, etwa einmal pro Stunde, läuft ein Countdown durch, etwa „Weihnachten: noch 10 Tage“;
  kurz vorher immer öfter. In der letzten Minute zählen die Sekunden herunter, bei null läuft ein Gruß mit Feuerwerk,
  etwa eine Minute lang. Antippen beendet ihn früher.
- **„Willkommen zurück!“** – erscheint, wenn man nach langer Abwesenheit (über 16 Stunden) wieder da ist.
- **Silvester** – in der letzten Minute des Jahres zählt die Wolke die Sekunden herunter, um Mitternacht gibt es ein
  Feuerwerk und „Frohes neues Jahr“. Nachrichten warten so lange und kommen danach; eine Nachricht vom 31.12. bleibt
  deshalb bis 1 Uhr nachts.
- **Vollmond** – bei Vollmond leuchtet der Halo silbern und „atmet“ langsam, solange das Mondbild zu sehen ist.

### Der Wolke eine Nachricht schicken

Die Wolke hat in Telegram einen eigenen Kontakt: **@BOTNAME** (den echten Namen trägt die Person ein, die die Wolke
eingerichtet hat).

1. In Telegram auf die Suche tippen, `BOTNAME` eingeben, den Kontakt öffnen und auf **Starten** tippen.
2. Beim ersten Mal antwortet die Wolke mit einer Nummer, der Chat-ID. Erst wenn diese Nummer auf der Einstellungsseite
   freigegeben ist (Abschnitt 7, „Nachrichten (Telegram)“, Knopf „Freigeben“), zeigt die Wolke die Nachrichten an.
   Fremde können der Wolke also nichts schicken. Dort steht neben jeder Chat-ID auch der Name, der vor der Nachricht
   läuft (zum Beispiel „Oma“); man kann ihn ändern oder leer lassen.
3. Danach einfach schreiben:

| Was man schreibt | Was die Wolke macht |
| --- | --- |
| Einen Text, z. B. `Schönen Abend!` | Läuft zweimal als Laufschrift, dann alle paar Minuten wieder, bis jemand dabei auf den Ring tippt. Dann kommt „Gelesen um 19:42“ zurück. Um 23:59 Uhr desselben Tages verfällt sie. |
| `/zeitraum 24.12. 18:00 - 26.12. 22:00 Frohe Weihnachten!` | Zeigt den Text in diesem Zeitraum immer wieder zwischen Uhrzeit und Wetter. Ohne Uhrzeit gilt der ganze Tag. |
| `/countdown 24.12. 18:00 Weihnachten \| Frohe Weihnachten!` | Zeigt etwa einmal pro Stunde „Weihnachten: noch 7 Tage“, zuletzt öfter und die Sekunden. Bei null läuft „Frohe Weihnachten!“ mit Feuerwerk. Den Gruß hinter dem Strich kann man weglassen, dann läuft der Name. |
| `/liste` | Zeigt alles Gespeicherte mit Nummern. |
| `/loeschen 2` oder `/loeschen alle` | Löscht Nummer 2 oder alles. |
| `/hilfe` | Erklärt die Befehle. |

Die Wolke schaut nur alle 10 Minuten bei Telegram nach. Bis eine Nachricht erscheint oder die Wolke antwortet, kann es
also bis zu 10 Minuten dauern. Die Anzeige kennt nur Buchstaben, Zahlen, Satzzeichen und ä ö ü ß; Emojis fallen weg.

---

## 4. Der Halo – was die Farben bedeuten

Der Halo ist der Lichtkranz rund um die Wolke.

**Ist die Anzeige an, zeigt er das Wetter draußen:**

| Farbe | Wetter |
| --- | --- |
| Warmes Orange-Gelb | Sonne |
| Dunkles Blau, ruhig | Klare Nacht |
| Sanftes Beige, nachts Blaugrau | Teils bewölkt |
| Grau | Bewölkt |
| Grau, langsam heller und dunkler | Nebel |
| Blau, langsam heller und dunkler werdend | Regen |
| Hellblau, langsam ins Weiße wechselnd | Schnee |
| Violett mit weißen Blitzen | Gewitter |

Das gilt auch im Dunkeln, dann leuchtet er nur ganz schwach und bei Gewitter ohne Blitze. Hat die Wolke kein Wetter,
bleibt der Halo aus.

**Ist die Anzeige aus und es ist dunkel**, leuchtet der Halo als schwaches, warmes Nachtlicht. Bei Tag bleibt er dann
aus. Während der Pause ist alles aus.

**Bei einer neuen Nachricht** atmet der Halo grün, solange sie über die Anzeige läuft.

**Bei einer Warnung** hat deren Farbe Vorrang vor dem Wetter (siehe Abschnitt 5).

---

## 5. Warnungen (Unwetter und Katastrophenschutz)

Die Wolke bekommt die amtlichen Warnungen für die eigene Gegend – vom Deutschen Wetterdienst (zum Beispiel Sturm,
Glätte, Gewitter) und vom Katastrophenschutz. Das sind dieselben Warnungen wie in der Warn-App NINA.

Die Farbe zeigt, wie ernst es ist:

| Farbe | Bedeutung | Was die Wolke tut |
| --- | --- | --- |
| Gelb | Hinweis | Nur ein kleines Dreieck oben rechts neben der Uhrzeit |
| Orange | Warnung | Text läuft zweimal über die Anzeige, Halo leuchtet orange |
| Rot | Ernste Warnung | Text läuft zweimal über die Anzeige, Halo leuchtet rot |
| Violett | Extreme Gefahr | Text läuft zweimal über die Anzeige, Halo leuchtet violett |

- Während der Text läuft, pulsiert der Halo.
- Danach bleibt ein kleines farbiges Dreieck oben rechts neben der Uhrzeit, solange die Warnung gilt.
- Auch wenn niemand im Raum ist, leuchtet der Halo dann schwach in der Warnfarbe. So sieht man beim Hereinkommen sofort,
  dass etwas los ist.
- **Einmal antippen** bestätigt die Warnung, der Text verschwindet.
- **Zweimal schnell antippen** zeigt die Warnungen noch einmal an.

Die Wolke ersetzt keine Sirene und kein Radio. Bei echter Gefahr bitte auf Radio, Fernsehen oder die Warn-App achten.

---

## 6. Bedienung mit dem Finger

Vorn auf der Wolke ist ein **blauer Ring**. Das ist die Taste. Man muss nicht drücken, leichtes Berühren reicht.

| Was man tut | Was passiert |
| --- | --- |
| **Einmal antippen** | Nächste Anzeige. Läuft gerade eine Meldung, wird sie bestätigt und verschwindet. Wartet eine ungelesene Nachricht, kommt sie sofort. |
| **Zweimal schnell antippen** | Die letzte Meldung noch einmal zeigen. |
| **3 Sekunden festhalten** | „Pause“: Anzeige und Halo gehen für **1 Stunde** aus. Einmal antippen beendet die Pause früher. |
| **10 Sekunden festhalten** | Info-Anzeige: WLAN, Adresse (IP) der Wolke, Version. |

Beim Festhalten wächst unten in der Anzeige ein Balken. Wird er **blau**, sind die 3 Sekunden für die Pause erreicht.
Läuft er ganz durch, kommt die Info-Anzeige.

Ist die Anzeige dunkel, weckt die erste Berührung sie nur auf. Erst die nächste Berührung schaltet weiter.

---

## 7. Die Einstellungsseite (für Neugierige, nicht nötig)

Die Wolke hat eine eigene kleine Internetseite. Man öffnet sie mit Handy, Tablet oder Computer, die im **selben WLAN**
sind wie die Wolke.

1. Den Browser öffnen.
2. Die Adresse eingeben: **http://wolkenpost.local**
   Klappt das nicht, die Zahlenadresse nehmen, die nach dem Einschalten über die Anzeige lief, zum Beispiel
   **http://192.168.178.42**.

**Adresse vergessen?** Den blauen Ring 10 Sekunden festhalten, dann läuft sie über die Anzeige („IP …“).
Oder die Wolke kurz ausstecken und wieder einstecken: Sobald sie im WLAN ist, läuft die Adresse zweimal durch.

Oben rechts lässt sich die Sprache umstellen (Deutsch oder Englisch). Sie gilt für die Seite und für die Texte
auf der Wolke selbst (Wochentage, „Willkommen zurück!“, WLAN-Hinweise). Warnmeldungen kommen immer auf Deutsch.
Die Wahl bleibt in der Wolke gespeichert und gilt für jedes Gerät, mit dem man die Seite öffnet.

Die Seite hat oben mehrere Reiter:

- **Übersicht** – ob die Wolke verbunden ist und seit wann sie läuft, die **Firmware** (hier gibt es Updates, siehe
  unten) und ganz unten **Neu starten**, falls einmal etwas hängt.
- **Nachrichten** – wer der Wolke über Telegram schreiben darf, mit dem Namen, der vor seinen Nachrichten läuft, und was
  gerade gespeichert ist. Darunter: wie oft eine Laufschrift pro Anzeige durchläuft (anfangs zweimal), wie oft eine ungelesene Nachricht
  wiederkommt, wie oft ein Countdown erscheint, wie lange eine kurze Zeitraum-Nachricht zu sehen ist, und die Farbe.
- **Seitenwechsel und Zeiten** – wie viele Sekunden Uhrzeit, Datum, Wetter, Raumtemperatur und Mond jeweils zu sehen
  sind (0 schaltet eine Seite ganz ab). Darunter, wie lange die Anzeige nach der letzten Bewegung an bleibt (Standard
  10 Minuten), nach wie vielen Stunden ohne Bewegung „Willkommen zurück!“ kommt (0 schaltet es ab), wie lange die Pause
  beim 3-Sekunden-Halten dauert und wie weich überblendet wird.
- **Helligkeit und Farben** – oben steht, wie hell es gerade im Raum ist (der Lichtwert, 0 ist dunkel, 4095 sehr hell),
  und wie hell Anzeige und Halo deshalb gerade leuchten. Darunter gibt es vier Stufen, von dunkel bis hell. Jede Stufe
  hat einen Lichtwert und je einen Regler für die Anzeige und den Halo. Die Stufe (oder die zwei Stufen), in deren Nähe
  der Raum gerade liegt, ist blau markiert. So geht es am einfachsten: das Zimmer so beleuchten, wie es oft ist (zum
  Beispiel abends nur mit einer Lampe), bei einer markierten Stufe **jetzt** antippen und die Regler schieben, bis es
  angenehm ist. Die Wolke ändert sich sofort. Am Ende **Speichern** tippen. Weiter unten die Farben von Nachtlicht,
  Laufschrift, Temperaturen und Halo je nach Wetter.
- **Temperatur** – zeigt, was der Sensor misst und was die Wolke anzeigt. Geht die Wolke im Vergleich zu einem anderen
  Thermometer immer etwas falsch, die Abweichung als **Korrektur** eintragen (zum Beispiel 1 oder -0,5) und
  **Speichern** tippen. Darunter, ab wie viel Grad eine Temperatur blau (kalt) oder orange (warm) erscheint.
- **Kalibrierung** – unter „Farben der Anzeige“ kann man die Farbe von Uhrzeit, Datum, Mond und Raumtemperatur selbst
  aussuchen. Auf das Farbfeld tippen, Farbe wählen, dann **Speichern**. **Standardfarben** stellt alles wieder zurück.
  Die übrigen Regler sind schon passend eingestellt; bitte nicht daran drehen.
- **Standort** – Koordinaten für das Wetter und der Regionalschlüssel für die Warnungen. Der Standort ist schon
  eingerichtet; bitte nur ändern, wenn man umzieht, und dafür am besten Bescheid geben.
- **Info** – feste Werte zum Nachschauen (zum Beispiel ab welcher Stufe Warnungen die Anzeige unterbrechen; ändern
  lässt sich hier nichts).

Jeder Kasten hat sein eigenes **Speichern**; **Standardwerte** trägt dort die ursprünglichen Werte ein (erst
**Speichern** übernimmt sie). Nach einem Update oder Neustart lädt sich die Seite von selbst neu.

### Updates

Gibt es eine neue Version, steht auf der Einstellungsseite **„Neue Version … verfügbar“**, und auf der Uhrzeit-Anzeige
leuchtet unten rechts ein einzelner **blauer Punkt**.

So wird es installiert:

1. Einstellungsseite öffnen.
2. Auf **Update installieren** tippen und die Rückfrage bestätigen.
3. Warten. Auf der Wolke steht „Update“ und ein Balken füllt sich. Danach startet sie von selbst neu.

Während des Updates bitte **nicht den Stecker ziehen**. Sollte doch etwas schiefgehen, kehrt die Wolke von selbst zur
alten Version zurück.

Die Wolke installiert nie etwas von allein. Ohne Tippen auf den Knopf bleibt alles, wie es ist.

---

## 8. Wenn etwas nicht klappt

| Was man sieht | Was man tun kann |
| --- | --- |
| Die Wolke ist dunkel | Normal, wenn 10 Minuten niemand da war. Vor der Wolke bewegen oder den blauen Ring antippen. Vielleicht ist auch die Pause an (3 Sekunden gehalten): einmal antippen. |
| Immer noch dunkel | Prüfen, ob das Netzteil in der Steckdose steckt. Einmal aus- und wieder einstecken. |
| Statt der Uhrzeit steht **--:--** | Keine Internetverbindung. Läuft das WLAN zu Hause? Ein paar Minuten warten. Hilft das nicht, öffnet die Wolke nach 3 Minuten das WLAN „Wolke-Setup“, siehe Abschnitt 2. |
| „WLAN einrichten …“ läuft durch | Die Wolke findet ihr WLAN nicht. Schritte aus Abschnitt 2 durchführen. |
| Es wird kein Wetter angezeigt | Das Wetter kommt erst, wenn die Wolke eine Weile online ist. Ist das Wetter älter als 2 Stunden, blendet die Wolke es lieber aus, statt Falsches zu zeigen. |
| Die Einstellungsseite geht nicht auf | Ist das Handy im selben WLAN wie die Wolke (nicht im Mobilfunk)? Statt „wolkenpost.local“ die Zahlenadresse versuchen (Abschnitt 7). |
| Irgendetwas hängt | Stecker ziehen, 10 Sekunden warten, wieder einstecken. Dabei geht nichts verloren: WLAN, Standort und Farben bleiben gespeichert. |

Hilft alles nichts: einfach beim Absender der Wolke melden. 😊

---

## Kurz zusammengefasst

- Die Wolke läuft von allein und geht an, wenn jemand da ist.
- **Antippen** = weiter oder Meldung bestätigen.
- **3 Sekunden halten** = 1 Stunde Ruhe.
- **10 Sekunden halten** = Info mit der Adresse der Wolke.
- **Halo-Farbe** = Wetter. **Gelb, Orange, Rot, Violett** mit Dreieck = Warnung.
- Einstellungen und Updates unter **http://wolkenpost.local**.
