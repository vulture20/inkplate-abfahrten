# Inkplate Abfahrten

Zeigt auf einer Inkplate 10 die nächsten Abfahrten von bis zu 3 Haltestellen,
das Wetter samt Vorhersage und die Uhrzeit. Eingerichtet wird alles über eine
Webseite auf dem Gerät. Das Aussehen folgt den Plugins von
[G19Screen](https://github.com/vulture20/G19Screen).

![Entwurf mit Beispieldaten](docs/tafel.png)

*Vom PC gezeichnetes Bild mit Beispieldaten, noch kein Foto vom Gerät.*

## Stand

| Schritt | Inhalt | Stand |
|---|---|---|
| 1 | Layout | fertig |
| 2 | WLAN-Einrichtung, mDNS, Webseite, Displaytest | fertig, Displaytest auf dem Gerät bestanden |
| 3 | Abfahrten, Wetter und Uhrzeit auf dem Display, Werkseinstellungen | gebaut, noch nicht auf dem Gerät getestet |
| 4 | Test und Feinschliff | läuft |

## Installation

Es gibt zwei Varianten der Inkplate 10:

| Gerät | Datei |
|---|---|
| von Soldered | `inkplate10v2.bin` |
| älter, von e-radionica | `inkplate10.bin` |

Die Dateien gibt es unter
[Releases](https://github.com/vulture20/inkplate-abfahrten/releases/latest).

1. Inkplate per USB anschließen und einschalten.
2. In Chrome oder Edge <https://espressif.github.io/esptool-js/> öffnen, auf
   **Connect** klicken und den seriellen Anschluss wählen.
3. Als Adresse `0x0` eintragen, die Datei wählen und **Program** klicken.
4. Danach die Inkplate neu starten.

Diese Dateien löschen gespeicherte Einstellungen.

### Aktualisieren

Ab Version 0.3.0 auf der Webseite unter **Update** die passende `-update.bin`
hochladen. Die Einstellungen bleiben erhalten. Dateien für die andere
Gerätevariante lehnt das Gerät ab. Startet die neue Version nicht richtig, kehrt
es beim nächsten Neustart zur alten zurück.

Von 0.1.0 oder 0.2.0 aus die `-update.bin` einmal per USB an Adresse `0x10000`
flashen. Nach einem Update über die Webseite wirkt dieser Weg nicht mehr
zuverlässig, dann per USB nur die vollständige Datei an `0x0` verwenden.

## Einrichtung

1. Ohne bekanntes WLAN öffnet das Gerät ein eigenes. Name und Passwort stehen
   auf dem Display.
2. Verbinden. Die Einrichtungsseite erscheint meist von selbst, sonst
   `http://192.168.4.1` öffnen und das eigene WLAN eintragen.
3. Nach dem Neustart zeigt das Display die Adresse, normalerweise
   `http://inkplate.local`.

Ist das WLAN später nicht erreichbar, öffnet das Gerät wieder sein eigenes und
versucht es nebenher weiter. Ohne Passwortschutz kann jeder im selben
WLAN die Einstellungen ändern und Updates hochladen.

### Passwortschutz

Lässt sich auf der Webseite ein- und ausschalten und gilt für die ganze Seite.
Die Übertragung ist nicht verschlüsselt (HTTP). Passwort vergessen: Das WLAN
kurz abschalten. Nach etwa 2 Minuten öffnet das Gerät sein eigenes WLAN, und
dort geht das Zurücksetzen auf Werkseinstellungen ohne Anmeldung.

## Fehlersuche

Unter **Protokoll** steht auf der Webseite jeder Abruf mit Dauer, Größe und
genauer Fehlerursache. Es liegt nur im Arbeitsspeicher und enthält keine
Passwörter, aber WLAN-Name und Haltestellen.

## Werkseinstellungen

**Zurücksetzen** ganz unten auf der Webseite löscht nach einer Rückfrage die
komplette Konfiguration samt WLAN-Zugang. Danach startet das Gerät neu und
öffnet wieder sein eigenes WLAN, zum Beispiel für die Einrichtung an einem
anderen Ort.

## Anzeige

Uhr und Abfahrten wechseln jede Minute. Das Wetter erscheint beim kompletten
Bildaufbau (alle 20 Minuten, einstellbar). Fällt ein Dienst aus, bleiben die
letzten Abfahrten stehen, und nach 5 Minuten steht „Stand hh:mm“ daneben.

## Displaymodi

Die Inkplate-Bibliothek kann partielle Updates nur in Schwarzweiß. `src/panel.cpp`
kombiniert beides: ein kompletter Bildaufbau in 8 Graustufen, danach partielle
Updates nur für die Bereiche mit Uhr und Abfahrten. Ob die Graustufen dabei
sauber stehen bleiben, prüft der **Displaytest** auf der Webseite.

## Entwicklung

```sh
pio run -e inkplate10v2            # Firmware bauen
python3 tools/make_fonts.py        # src/fonts_data.* neu erzeugen (Pillow)
```

`test/test_core.cpp` prüft die Teile ohne Hardware, `test/preview.cpp` zeichnet
die Bildschirme auf dem PC. Die Aufrufe stehen in `.github/workflows/ci.yml`.

Neue Version veröffentlichen: Nummer in `platformio.ini` und Eintrag in
`CHANGELOG.md` anpassen und auf `main` pushen. Tag und Release entstehen dann
automatisch.

## Daten und Lizenz

- Abfahrten: [Transitous](https://transitous.org), [Quellen](https://transitous.org/sources/)
- Wetter: [Open-Meteo](https://open-meteo.com), CC BY 4.0
- Schrift: [Inter](https://rsms.me/inter/), SIL Open Font License (`fonts/OFL.txt`)

Der Code steht unter der [AGPL-3.0](LICENSE).
