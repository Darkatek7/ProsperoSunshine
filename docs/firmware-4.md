# Firmware 4.x

Stand: 15. Dezember 2026. Firmware 4.00 bis 4.51 hat einen eigenen Video-Datensatz für die Aufnahme und einen anderen
Insert-Aufruf für das virtuelle Pad. Beides fand ein Mitwirkender auf **einer** PS5 mit 4.03 (Issue 75, PR 85, Moonlight 6.2.0
für Windows). Der Host trägt es seit dem Stand dieses Dokuments; verifiziert ist nur, was unter „Gemessen“ steht. Allgemeines
zum Porten: `docs/firmware-porting.md`, die Sonde: `docs/firmware-probe.md`.

## Gemessen (4.03, eine Konsole)

- **H.264 1080p60 mit Spielton** (Avcap2, 2 Kanäle): `OpenVideo`, `Start`, `OpenAudio` und der Audio-`Start` liefern 0. Zwei
  Streams von 320 s und 389 s; `sent_kbps` 35284 bei einer Grenze von 50000, und 39717 bei 38988 verlangten (die Rate-Felder
  wirken, anders als auf 9.x und 10.x; eine Messung). Zweimal `PS capture lost (4)` im Abstand von 3 s beim Wechsel der Bildschirme:
  `ReadVideo rc=0x81950009`, der Host öffnete in etwa 400 ms neu, `recoveries` zählt es. `missing_frames` bleibt ohne Reference
  Frame Invalidation immer 0 und sagt hier nichts.
- **Virtuelles Pad:** hinzufügen (`0xC018482A`) und entfernen (`0x80104850`) wie auf 13.00. Der Insert-Aufruf von 13.00 und 10.20
  (`0x8018482C`, 0x18-Byte-Anfrage) scheitert dort mit -35 bei jedem Handle; `libScePad` von 4.03 ruft `0x8010482C` mit einer
  16-Byte-Anfrage `{ u32 handle; u32 pad; u64 block* }` (`scePadVirtualDeviceInsertData`, Modul-Offset `0x9ad0`, gelesen).
  Damit bewegt sich der Fokus auf der Startseite, der Controller geht im Menü der Konsole und über Moonlight, und das Entfernen am
  Ende des Streams liefert 0 (vorher -2). Der Block (0xa8 Bytes) ist wie auf 13.00 aufgebaut (`docs/re/pad-input.md`).
  Tastatur und Maus gehen auf 4.03 schon immer (eigene ioctls).

## Prüfrunde mit 1.0.0-rc.2 (4.03, Bericht des Mitwirkenden vom 15. Dezember 2026, Issue 75)

Die Runde aus dem Abschnitt „Prüfrunde auf 4.03“ unten ist gelaufen, mit dem Release 1.0.0-rc.2 auf derselben Konsole. Das sind
Angaben des Mitwirkenden aus seinem Kommentar, hier nicht nachgemessen.

- **H.264 1080p60** mit Spielton und Controller: zehn Streams ohne fehlendes Bild. Vier Aufnahmeverluste (Lesefehler und
  Statusfehler, nicht die Wiederherstellung nach leeren Lesungen), je in etwa 0,4 s neu geöffnet. Der Audiokanal öffnete in 15 bis 20 ms neu.
- **1440p und 4K verlangt:** beide liefen als 1080p60.
- **Schalter „150 Mbit/s“:** wirkt. 99 bis 119 Mbit/s gesendet bei 1080p60, der längste Lauf 161 s bei etwa 107 Mbit/s.
- **Schalter „Unter 1080p“:** wirkt. 720p60, bis etwa 118 Mbit/s.
- **Virtuelles Pad:** zehnmal von zehn sauber hinzugefügt und entfernt. Einmal, 2,8 s nach einem Aufnahmeverlust, schrieb das Log,
  die Konsole gebe das virtuelle Pad nicht mehr an sein Profil („its input reaches no one“), bis zum nächsten Stream.
- **Firmware-Sonde** (144 s, vollständig): Der Datensatz von 4.x öffnet und startet. Rate 3/20/50 Mbit/s verlangt, 3,9/11,1/34,1
  geliefert. `SetVideoBitrate` rc=0. Kleinster QP 20 bei 20 Mbit/s gab 17,1 Mbit/s (QP 35: 10,6; QP 28: 11,2). H.264-Modi mit Bildern:
  360p60, 540p60, 720p60, 1080p30, 1440p60, 2160p60. Zwecke 1, 2, 5, 6 und 7 ok. Ressourcen 180, 185 und 182 ok, 177 und 175
  liefern `0x80c78000`.
- **Wächter:** Der Validator wies die Wörter `0x80`, `0x100` und `0x170` ab (roh `0x81950001` bei `OpenVideo`). `0x170` ist neu. Der Host
  schreibt `0x170` auf 4.x nie (zwischen der Höhe bei `0x16c` und dem Block bei `0x190`). `0x21c` und `0x228`, im früheren Lauf
  abgewiesen, wurden diesmal nicht abgewiesen: die abgewiesene Menge schwankt zwischen Läufen.
- **Nicht versucht:** HEVC und HDR (auf 4.x ohnehin nicht angeboten).

## Der Datensatz

Die Offsets und Konstanten stammen aus dem 4.03-Profil von PBS-Payload (GPL-3.0, `payload/src/platform/ps5/offset/403.c`; nur
Fakten, kein Code, wie im Issue vereinbart). Gebaut wird er in `src/platform/ps5/legacy4_record.h`, benutzt in `capture.c`
(`ps_capture_build_config`). Für 3.20 und 5.x stehen andere Größen in derselben Quelle (`docs/firmware-porting.md`, Tabelle „Datensatz
unter 9.60“); sie sind nicht umgesetzt.

| Bereich | Offset | Inhalt |
| --- | --- | --- |
| Gesamtgröße | `0x00` | `0x230`; danach `0x08`: `0x28` |
| Zweck, Auflösung, Takt, Ressource | `0x14`, `0x18`, `0x1c`, `0x28` | 2 (Remote Play), Nummer der Auflösung, 0/1 (30/60 Hz), 180 |
| Rate-Block | `0x90` (Größe `0x68`) | `+8`: `0x20`; `+0x10` Durchschnitt, `+0x14` Spitze, `+0x18` Bits je Bild, `+0x1c`/`+0x20` kleinster und größter QP (35 und 51) |
| Art der Anfrage | `0x100` | bleibt 0 (der Validator schützt das Wort); die Gruppe `0xf8` bis `0x148` bleibt 0 |
| Bild-Block | `0x148` (Größe `0xe8`) | `+8`: `0x40`; Breite/Höhe bei `0x168`/`0x16c` |
| Einfügeblock | `0x190` (Größe `0x88`) | danach `0x80` Bytes `0xff` |
| Video-out-Modus | `0x218` | der Wert von `sceAvcap2GetVideoOutMode` |
| Maskenmodus und Rest | `0x21c`, `0x220`, `0x228`, `0x22c` | 2, `0x10` (64 Bit), 1, Byte 1 |

Die Auflösungsnummern sind die der 4.x-Liste (480, 640, 960, 1280, 1920, 3840 Pixel breit): 360p bis 1080p behalten ihre Nummern
1 bis 4, 2160p wäre 5, und es gibt kein 1440p (es würde 1080p). 2160p als 5 ist auf 4.03 belegt: Mit der Sonde aus 1.0.0 (Issue 100, 29. Dezember 2026,
Ausgabe 2160p, Home-Bildschirm, Ressource 182, 6 Mbit/s) nahm ein Nutzer 60 Bilder in 3840x2160 auf, H.264 Main, Level 6.0,
59,94 fps, fehlerfrei dekodiert. Es ist kein hochskaliertes 1080p: einmal auf 1080p und zurück gerechnet weicht das Bild deutlich
ab (38,6 dB PSNR; die 1080p-Aufnahme desselben Bildschirms, auf 4K vergrößert, 50,4 dB). Der Host fragt 2160p nur mit dem Schalter
an, 1440p nie.

**Die Wörter, die der Validator auf 4.03 schützt**, fand die Firmware-Sonde: `0x80`, `0x100`, `0x21c`, `0x228` (9.60 und 13.00:
`0x80`, `0x168`, `0x1d8`, `0x2a8`). In diesem Datensatz sind `0x100`, `0x21c` und `0x228` die Art, der Maskenmodus und der Maskenmodus
plus `0xc`; deshalb gilt die Aufteilung als belegt. `libSceAvcap2` hat `OpenVideo` dort bei `0x340`.

`ps_capture_record_shift()` sagt auf 4.x weiter -0x20 (wie für alles unter 10), und das ist kein Maß: wer einen Datensatz nach
Offsets baut oder liest, fragt zuerst `ps_capture_legacy_record()` und nimmt `ps_capture_record_size()` und `ps_capture_mode_offset()`
(Sonde, Tests). Die Zeilen mit 13.00-Wörtern (Codec, Bittiefe, Slice-Felder, Rate bei `0xc8`) schreibt der 4.x-Datensatz nicht.

## Was der Host auf 4.x anbietet

| Funktion | Verhalten | Grund |
| --- | --- | --- |
| H.264 bis 1080p60 | an | gemessen |
| HEVC, HDR | **nicht angeboten, der Schalter wirkt nicht** | `ReadVideo2`, `ReadVideo3`, `GetNonVclNalUnitStream3`, `GetImagePasteMemory`, `GetVideoEncoderCapability` und sechs weitere Exporte fehlen auf 4.03; ohne `ReadVideo2` kann der Host HEVC nicht lesen. Der Datensatz hat auch kein Wort für den Codec |
| 4K | Schalter „1440p and 4K“ | die Sonde bekam auf 4.03 echtes 3840x2160 mit 60 fps (oben); ein Nutzer streamte damit 437 s ohne fehlendes Bild, 30988 kbit/s (LAN, Log vom 31. Dezember 2026, Issue 100) |
| 1440p | **nicht angeboten** | der Datensatz hat kein 1440p. Ein Client, der es verlangt, bekommt 1080p, auch mit dem Schalter (`choose_capture_mode` in `src/video/capture_mode.hpp`; `tests/capture_mode_test.cpp`, `tests/experimental_test.cpp`) |
| Modi unter 1080p | Schalter „Unter 1080p“ | der Datensatz kennt 360p bis 720p, auf 4.x nicht gemessen |
| Bitrate über 50 Mbit/s | Schalter „150 Mbit/s“ | der Datensatz hat Rate-Felder und die 4.03-Messung folgt dem Verlangten; über 50 Mbit/s nicht gemessen |

In der App und auf der Web-Seite steht bei HEVC und HDR auf 4.x „No effect here“ (mit eigener Hilfe je Schalter), bei den
Schaltern für 4K und die Bitrate nicht mehr (`ps_exp_legacy4` und `ps_exp_short_record` in `app/src/psapp/experimental_list.h`).
Die Stream-Auswertung der Web-Seite behandelt den Encoder auf 4.x wie auf 13.00 als einen, der der Rate folgt (`rate_honoured`).

## Der Insert-Aufruf des Pads

`pad.c` schickt beim ersten Insert die lange Form (`0x8018482C`, 0x18 Byte) und, wenn die scheitert, die kurze (`0x8010482C`,
0x10 Byte), und merkt sich die, die ging. 13.00 und 10.20 schicken, was sie immer schickten, die kurze Form wird dort nie gesendet
(`tests/pad_insert_test.c` mit einem nachgebildeten `/dev/hid`). Ungeprüft: was die Konsole auf 13.00 oder 10.20 täte, wenn dort der
erste Insert aus einem anderen Grund scheiterte und die kurze Form einmal geschickt würde; sie wird nur versucht, solange noch keine
Form gegangen ist.

## Grenzen und Offenes

- **Eine Konsole, eine Version.** 4.03 ist gemessen, 4.00 und 4.51 nicht (Zeilen „guess“ in `tests/capture_firmware_test.c`; PBS hat
  für beide denselben Datensatz). Firmware 5.x hat eine andere Größe (`0x298`) und bekommt weiter den Datensatz von 9.60, ungeprüft.
- **Nicht versucht auf 4.03:** HEVC, HDR, Clients außer Moonlight für Windows. Modi unter 1080p, Bitraten über 50 Mbit/s und die Anfragen für 1440p/4K sind im Bericht oben (nicht hier gemessen).
- **PBS meldet** (Issue 42 von PBS-Payload), dass der Dienst auf 4.03 sogar eine bytegenaue Kopie der eigenen Anfrage des Konstruktors
  mit `0x81950001` abwies, und dass 4.x „Art 1“ mit vier Deskriptor-Zeigern wolle, die im bauenden Prozess gültig sind. Der Aufbau
  hier ist der „synthetische“ von PBS, und der ging; wer mehr in den Datensatz schreibt, kann ihn verderben.
- **Controller-Tabelle:** auf 4.03 ist sie „unsupported (mismatch)“, ein an der Konsole angemeldetes Profil zählt deshalb als belegt,
  und das Pad wird dafür abgelehnt. Abhilfe: das Profil an der Konsole vorher abmelden. Der Host ändert das nicht.
- **Nach einer Aufnahme-Unterbrechung** (`PS capture lost (4)` beim Wechsel der Bildschirme) öffnet der Host neu; die Messung zeigt
  400 ms und kein fehlendes Bild, aber nur zwei Fälle.
- **Kernel-Version:** `sceKernelGetSystemSwVersion` meldet in der Homebrew-Umgebung „9.040.001“; die Firmware (4.03) kommt aus dem Kernel
  (`kernel_get_fw_version`), und danach richtet sich alles hier.

## Prüfrunde auf 4.03 (vereinbart in Issue 75, gelaufen am 15. Dezember 2026, Ergebnis oben)

Seitdem geändert: Der Schalter für 1440p und 4K wirkt auf 4.x (Issue 100), die Punkte 2 und 3 gelten so nur ohne ihn.

Mit einem Testbuild dieses Stands, auf derselben Konsole:

1. H.264 1080p60 mit Ton, mindestens 5 Minuten, `recoveries` und `sent_kbps` aus `STREAMS`/`HISTORY` notieren.
2. Je ein Stream, dessen Client **1440p** und **4K** verlangt: beide müssen als 1080p laufen und dürfen keinen fehlgeschlagenen Stream
   erzeugen (Client-Auflösung 1920x1080, `sunshine.log`: 1080p-Modus).
3. In der App die Schalter „150 Mbit/s“ und „Unter 1080p“ einzeln einschalten und je einen Stream versuchen (720p, über 50 Mbit/s);
   HEVC, HDR und 1440p/4K müssen „No effect here“ zeigen.
4. Controller: Profil abmelden, Stream mit Controller, Tasten im Menü der Konsole.
5. Die Firmware-Sonde (`firmware_probe.elf`): sie erkennt 4.x am Datensatz des Hosts und prüft statt der Größen- und Kopf-Suche von
   13.00 den Datensatz von 4.x offen und gestartet, danach Wächter (Wörter, in die 180 geschrieben die Öffnung verweigert), Rate (3, 20
   und 50 Mbit/s, kleinster QP 35/28/20), Modi von 360p bis 2160p (nur H.264) und Zwecke. QP-Paare, Raten-Suche und die Codec-Phase
   laufen dort nicht (wer nur diese Phasen will, schreibt `host symbols layout guards rate modes purposes` in
   `firmware_probe.phases`).
   Der Bericht nennt am Ende, ob der Datensatz von 4.x startet und ob der Encoder der Rate folgt.
