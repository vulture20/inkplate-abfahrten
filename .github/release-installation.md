
## Welche Datei?

| Gerät | Update über die Webseite (ab 0.3.0) | Erste Installation per USB (Adresse `0x0`) |
|---|---|---|
| Inkplate 10 von Soldered | `inkplate10v2-update.bin` | `inkplate10v2.bin` |
| ältere Inkplate 10 von e-radionica | `inkplate10-update.bin` | `inkplate10.bin` |

- **Von 0.1.0 oder 0.2.0:** die `-update.bin` einmal per USB an Adresse `0x10000` flashen. Die Einstellungen bleiben erhalten.
- **Nach dem ersten Update über die Webseite** per USB nur noch die Datei für die erste Installation an `0x0` flashen. Sie löscht die Einstellungen.

USB-Flashen geht in Chrome oder Edge mit [esptool-js](https://espressif.github.io/esptool-js/).
`SHA256SUMS.txt` enthält die Prüfsummen.
