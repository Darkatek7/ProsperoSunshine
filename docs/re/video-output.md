# Ausgabeauflösung ohne Bildschirm (statisch)

Stand 2026-12-29, Firmware 13.00. Statische Analyse von `SceSysAvControl`, dem Dienst, der die Ausgabe wählt. Live geprüft ist nur,
was unter „Gemessen“ steht. Anlass: Wunsch in Issue 98, über 1080p zu streamen, obwohl der Fernseher nur 1080p kann.

## Gemessen (13.00, 29. Dezember 2026)

`v_mode` ist die Einstellung „Auflösung“, gelesen und geschrieben mit `video_mode_probe.elf` oder im Menü der Konsole gewählt. Je ein
Stream vom Home-Bildschirm, 4K HEVC verlangt. Der Bildschirm am Kabel kann 4K.

| `v_mode` | HDMI-Kabel | Geliefert | `video out mode` |
| --- | --- | --- | --- |
| 4 (so vorgefunden) | ohne eingeschaltet | 3840x2160 | `0x138` |
| 0, im Betrieb geschrieben | ohne eingeschaltet | 3840x2160 | `0x138` |
| 0 | ohne eingeschaltet | 3840x2160 | `0x138` |
| 0 (1080p, im Menü gewählt) | steckt | 1920x1080, 4K abgelehnt (`0x81950008`) | `0x14` |
| 19 (Automatisch, im Menü gewählt) | steckt | 3840x2160 | `0x13c` |
| 19 | im Betrieb abgezogen | 3840x2160 | `0x13c` |
| 0 | im Betrieb abgezogen | 1920x1080, 4K abgelehnt | `0x14` |

* **Ohne Kabel eingeschaltet gibt die Konsole 4K aus, auch wenn 1080p eingestellt ist.**
* **Im Betrieb abgezogen behält sie den letzten Ausgabemodus.** Wer mit 1080p lief, bleibt dabei.
* Ein Payload darf die Einstellung lesen und schreiben, und sie übersteht den Neustart. Im Betrieb ohne Kabel geschrieben (4 auf 0)
  änderte sie die Ausgabe nicht. Ob ein Schreiben mit gestecktem Kabel sofort wirkt, ist nicht gemessen.

Nutzerbericht aus Issue 98 (14.42, Fernseher mit 1080p): 1440p und 4K kommen, wenn die Konsole nach dem Abziehen des Kabels in den
Ruhemodus geht und wieder aufwacht. Steckt man das Kabel ein, schaltet die Ausgabe um und bleibt so bis zum nächsten Ruhemodus.

## Wie der Dienst die Auflösung wählt

* Die Einstellung „Auflösung“ ist `v_mode`, Registry `0x0A030000`, Vorgabe 19. Gelesen in `0x42c975`: 0 ist 1080p, 6 verlangt
  2160p, 4, 5 und alles über 6 (also auch 19) nehmen den Weg für „Automatisch“; 1 bis 3 sind kleinere Modi. Die Tabelle bei
  `0x4e4260` hat Einträge {Schlüssel, Vorgabe, Name}, in dieser Reihenfolge.
* Automatisch und 2160p (`0x42c360`) richten sich nach den Fähigkeiten des Monitors aus dem EDID. Ein 1080p-Fernseher begrenzt sie.
* Ohne Kabel setzt der Dienst die Monitordaten auf feste Werte zurück (`0x43ea70`, `0x43ee00`), nicht auf die des letzten
  Bildschirms. Den Ausgabemodus ändert das Abziehen trotzdem nicht (gemessen, oben). Warum das Einschalten ohne Kabel 4K ergibt, ist
  aus der Analyse nicht geklärt.
* Der Dienst schreibt seine Wahl ins Kernel-Log (`[AvControl] video: port:HDMI 3840_2160P_5994 ...`, `port0(res: 0xc ...)`).

## Wege per Software

1. **Registry `v_mode`** über `sceRegMgrSetInt`, derselbe Wert wie im Menü der Konsole. Kein Eingriff in fremde Prozesse. Ohne Bildschirm
   im Betrieb wirkungslos (oben); mit einem 1080p-Fernseher begrenzt ihn der Fernseher.
2. **`fake_monitor_mode`**, Registry `0x0A710000`: Der Dienst gibt dann einen Monitor „fake monitor“ mit eigenen Fähigkeiten vor und
   schaltet das ab, sobald HDMI steckt (`0x41bd70`, `0x438db0`). Bedingungen: kein HDMI, normaler Modus, `hdcp_off_mode` = 1 (oder ein
   gleichwertiges Kennzeichen im Dienst) und eine von zwei Konsolenarten, dem Namen in den Meldungen nach (`isDevMode`) wohl
   Entwicklergeräte. Auf einer normalen Konsole ginge das vermutlich nur mit einer Änderung im Speicher des Dienstes.
3. **`sceVideoOutSysConfigureOutputMode`**: Argumente unbekannt, nicht untersucht. `sceVideoOutSysConfigureLayout(0x80 | 0x81, 0, 0, 0)`
   wählt nur zwischen HDMI und USB-C (Projekt PS5-USB-C-to-DP, MIT) und setzt dort einen echten Empfänger voraus.

## Folgerung

Für den Fall aus Issue 98 (streamen ohne Bildschirm) braucht es keine Umschaltung per Software: Konsole ohne HDMI-Kabel einschalten.
Ob sich die Ausgabe im Betrieb ohne Neustart umschalten lässt, ist offen.
