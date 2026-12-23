
## Welche Datei?

| Gerät | Erste Installation (Adresse `0x0`) | Aktualisieren (Adresse `0x10000`) |
|---|---|---|
| Inkplate 10 von Soldered | `inkplate10v2.bin` | `inkplate10v2-update.bin` |
| ältere Inkplate 10 von e-radionica | `inkplate10.bin` | `inkplate10-update.bin` |

Flashen geht in Chrome oder Edge mit [esptool-js](https://espressif.github.io/esptool-js/).
Beim Aktualisieren bleiben die Einstellungen erhalten, die erste Installation löscht sie.
`SHA256SUMS.txt` enthält die Prüfsummen.
