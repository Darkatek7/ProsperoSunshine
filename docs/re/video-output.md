# Ausgabeauflösung ohne Bildschirm (statisch)

Stand 2026-12-29, Firmware 13.00. Statische Analyse von `SceSysAvControl`, dem Dienst, der die Ausgabe wählt. **Nichts davon ist
live geprüft**, außer dass 4K ohne Bildschirm ankommt (`STATUS.md`, „Einschalten ohne Bildschirm“). Anlass: Wunsch in Issue 98, über
1080p zu streamen, obwohl der Fernseher nur 1080p kann.

## Wie der Dienst die Auflösung wählt

* Die Einstellung „Auflösung“ ist `v_mode`, Registry `0x0A210000`. Gelesen in `0x42c975`: 0 ist 1080p, 6 verlangt 2160p, 4 und 5
  nehmen den Weg für „Automatisch“; 1 bis 3 sind kleinere Modi. Die Bedeutung von 4 gegen 5 ist offen.
* Automatisch und 2160p (`0x42c360`) richten sich nach den Fähigkeiten des Monitors aus dem EDID. Ein 1080p-Fernseher begrenzt sie.
* Ohne Kabel setzt der Dienst die Monitordaten auf feste Werte zurück (`0x43ea70`, `0x43ee00`), nicht auf die des letzten
  Bildschirms. Das spricht dafür, dass Abziehen auch nach einem 1080p-Fernseher reicht. Es ist eine Vermutung: Aus den festen Werten
  allein folgt das gemessene 4K noch nicht, ein Teil des Wegs ist also nicht verstanden.
* Der Dienst schreibt seine Wahl ins Kernel-Log (`[AvControl] video: port:HDMI 3840_2160P_5994 ...`, `port0(res: 0xc ...)`).

## Wege per Software

1. **Registry `v_mode`** über `sceRegMgrSetInt`, derselbe Wert wie im Menü der Konsole. Kein Eingriff in fremde Prozesse. Offen: ob
   der Dienst ihn ohne Neustart übernimmt, und ob ein Payload ihn schreiben darf.
2. **`fake_monitor_mode`**, Registry `0x0A7A0000`: Der Dienst gibt dann einen Monitor „fake monitor“ mit eigenen Fähigkeiten vor und
   schaltet das ab, sobald HDMI steckt (`0x41bd70`, `0x438db0`). Bedingungen: kein HDMI, normaler Modus, `hdcp_off_mode` = 1 (oder ein
   gleichwertiges Kennzeichen im Dienst) und eine von zwei Konsolenarten, dem Namen in den Meldungen nach (`isDevMode`) wohl
   Entwicklergeräte. Auf einer normalen Konsole ginge das vermutlich nur mit einer Änderung im Speicher des Dienstes.
3. **`sceVideoOutSysConfigureOutputMode`**: Argumente unbekannt, nicht untersucht. `sceVideoOutSysConfigureLayout(0x80 | 0x81, 0, 0, 0)`
   wählt nur zwischen HDMI und USB-C (Projekt PS5-USB-C-to-DP, MIT) und setzt dort einen echten Empfänger voraus.

## Prüfplan

1. Ohne Kabel: `v_mode` nur lesen, dazu das Kernel-Log und die gelieferte Größe.
2. Im Menü 1080p einstellen, ohne Kabel booten, messen. Erwartet: 1080p.
3. `v_mode` auf den Wert aus Schritt 1 schreiben, messen; wenn nötig nach einem Neustart noch einmal.
4. Die Einstellung zurückstellen.
