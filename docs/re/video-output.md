# Ausgabeauflösung ohne Bildschirm (statisch)

Stand 2026-12-29, Firmware 13.00. Statische Analyse von `SceSysAvControl`, dem Dienst, der die Ausgabe wählt. Live geprüft ist nur,
was unter „Gemessen“ steht. Anlass: Wunsch in Issue 98, über 1080p zu streamen, obwohl der Fernseher nur 1080p kann.

## Gemessen (13.00, ohne HDMI-Kabel eingeschaltet, 29. Dezember 2026)

`video_mode_probe.elf` liest und schreibt `v_mode`. Danach je ein Stream vom Home-Bildschirm, 4K HEVC verlangt:

| `v_mode` | Zeitpunkt | Geliefert | `video out mode` |
| --- | --- | --- | --- |
| 4 (so vorgefunden) | nach dem Einschalten | 3840x2160 | `0x138` |
| 0 | gleich nach dem Schreiben | 3840x2160 | `0x138` |
| 0 | nach Ausschalten und Einschalten | 3840x2160 | `0x138` |

Ein Payload darf die Einstellung also lesen und schreiben, und sie übersteht den Neustart. **Ohne Bildschirm hat sie aber nichts
geändert: Die Ausgabe blieb 4K.** Dass 0 für 1080p steht, ist nur gelesen, nicht mit Bildschirm geprüft. Der alte Wert 4 ist
zurückgeschrieben. Offen: eine Konsole, die vorher an einem 1080p-Bildschirm lief.

## Wie der Dienst die Auflösung wählt

* Die Einstellung „Auflösung“ ist `v_mode`, Registry `0x0A030000`, Vorgabe 19. Gelesen in `0x42c975`: 0 ist 1080p, 6 verlangt
  2160p, 4, 5 und alles über 6 (also auch 19) nehmen den Weg für „Automatisch“; 1 bis 3 sind kleinere Modi. Die Tabelle bei
  `0x4e4260` hat Einträge {Schlüssel, Vorgabe, Name}, in dieser Reihenfolge.
* Automatisch und 2160p (`0x42c360`) richten sich nach den Fähigkeiten des Monitors aus dem EDID. Ein 1080p-Fernseher begrenzt sie.
* Ohne Kabel setzt der Dienst die Monitordaten auf feste Werte zurück (`0x43ea70`, `0x43ee00`), nicht auf die des letzten
  Bildschirms. Das spricht dafür, dass Abziehen auch nach einem 1080p-Fernseher reicht. Es ist eine Vermutung: Aus den festen Werten
  allein folgt das gemessene 4K noch nicht, ein Teil des Wegs ist also nicht verstanden.
* Der Dienst schreibt seine Wahl ins Kernel-Log (`[AvControl] video: port:HDMI 3840_2160P_5994 ...`, `port0(res: 0xc ...)`).

## Wege per Software

1. **Registry `v_mode`** über `sceRegMgrSetInt`, derselbe Wert wie im Menü der Konsole. Kein Eingriff in fremde Prozesse. Ohne Bildschirm
   wirkungslos (oben); mit einem 1080p-Fernseher begrenzt ihn der Fernseher.
2. **`fake_monitor_mode`**, Registry `0x0A710000`: Der Dienst gibt dann einen Monitor „fake monitor“ mit eigenen Fähigkeiten vor und
   schaltet das ab, sobald HDMI steckt (`0x41bd70`, `0x438db0`). Bedingungen: kein HDMI, normaler Modus, `hdcp_off_mode` = 1 (oder ein
   gleichwertiges Kennzeichen im Dienst) und eine von zwei Konsolenarten, dem Namen in den Meldungen nach (`isDevMode`) wohl
   Entwicklergeräte. Auf einer normalen Konsole ginge das vermutlich nur mit einer Änderung im Speicher des Dienstes.
3. **`sceVideoOutSysConfigureOutputMode`**: Argumente unbekannt, nicht untersucht. `sceVideoOutSysConfigureLayout(0x80 | 0x81, 0, 0, 0)`
   wählt nur zwischen HDMI und USB-C (Projekt PS5-USB-C-to-DP, MIT) und setzt dort einen echten Empfänger voraus.

## Nächster Schritt

Mit Kabel im Menü 1080p wählen und messen (erwartet 1080p), dann das Kabel ziehen und noch einmal messen. Kommt danach 4K, braucht es
für den Fall aus Issue 98 keine Umschaltung per Software.
