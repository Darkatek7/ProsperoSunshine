# Firmware-Matrix

## Prüfbereich für 1.0.0-rc.2

Stand 15. Dezember 2026. Abnahme am Startbildschirm auf 13.00 im LAN mit Linux-Testclient.
[Controller und Audio](controller-compatibility.md) getrennt nach Client und Messweg.
Für 4.03 liegen Messungen am Beitrag zu PR 85 vor. Der integrierte Kandidat braucht dort einen eigenen Test.
Bei [5.1 auf 13.00](https://github.com/Darkatek7/ProsperoSunshine/issues/18#issuecomment-7707041014) meldete
das Display sechs LPCM-Kanäle. Die Pegelproben im Log von 0.9.4 zeigten nur auf den ersten beiden Kanälen Signal.

## Prüfbereich für 1.0.0-rc.1

Stand 12. Dezember 2026. Die erste Abnahme gilt für Firmware 13.00, Linux-Testclient auf Basis von
Moonlight Common C im LAN, 1920 × 1080 bei 60 Hz und abgestecktes HDMI. Die Messungen stehen in
[STATUS.md](../STATUS.md#100-rc1-auf-1300).

| Firmware | Client und Verbindung | Ergebnis für RC1 |
| --- | --- | --- |
| 13.00 | Linux-Testclient im LAN, H.264 und HEVC | Normal und Debug je 30 s geprüft, Upgrade und Rückkehr mit erhaltenen Kopplungen geprüft |
| 13.00 | Zwei gekoppelte Linux-Testclients, H.264 | 15 s gleichzeitig ohne Lücke |
| 13.00 | Linux-Testclient, zehn neue Sitzungen | Zehn Verbindungen, einmal 1,52 s Bildpause mit Audioverlust. Langzeittests offen |
| 10.20 | PS5 Pro der zweiten Prüfstation | Frühere Messungen, kein RC1-Lauf |
| Weitere | Alle | Kein RC1-Nachweis |

Die Tests mit zwei Identitäten laufen auf einem Linux-Rechner. Für andere Moonlight-Programme,
Fernzugriff, TV-Standby und Eingabe mit einem echten DualSense sind eigene Messungen nötig.

## Frühere Versionen

Stand: 10. November 2026, Host 0.6.0; am 20. November 2026 ergänzt um 12.40 (Issue 62, Diagnosebericht mit Host 0.6.6), am
22. November um 11.40 (Issue 61, Diagnoseberichte mit Host 0.6.6 und Messungen des Nutzers), am 29. November um 8.60
(Issue 57), 12.20 (Issue 64), den späteren Stand von 11.20 (Issue 37) und 13.60 (Issue 1) und um die Clients. Dafür sind
alle Issues und Pull Requests bis zum 29. November durchgesehen; die Kurzfassung für Nutzer steht in der README unter
„What is verified“.
Was auf welcher Firmware nachgewiesen ist, mit dem Nachweis. Geprüft sind nur 13.00 und 10.20 (`STATUS.md`, „Kurzfassung“);
alles andere sind Berichte anderer oder Vermutungen. Was am Host firmwareabhängig ist und wie eine neue Version geprüft wird:
`docs/firmware-porting.md`. Die Sonde für eine unbekannte Firmware: `docs/firmware-probe.md`.

## Zustände

Jede Zelle hat genau einen von vier Zuständen:

- **geprüft:** hier gemessen, mit dem Weg in `STATUS.md` oder im Archiv (`docs/status-archive.md`). Auf 10.20 stammen die
  Messungen von der PS5 Pro eines Mitwirkenden, die das Projekt als Prüfkonsole führt.
- **Bericht:** jemand anderes hat es gesehen; dahinter steht, womit (Log, Diagnosebericht, Sondenbericht oder nur die Aussage).
  Ein Bericht kann positiv oder negativ sein. Er wird nicht zu „geprüft“, auch wenn er gut belegt ist.
- **ungeprüft:** niemand hat es berichtet. Was der Host dort tut, folgt nur aus dem Code.
- **geht nicht:** mit dem Fehlercode aus einem Log. Ohne Code ist ein Fehlschlag ein negativer Bericht.

## Matrix

Die Firmware steht so da, wie `kernel_get_fw_version()` sie liefert. „Datensatz“ ist die Größe des Video-Datensatzes, den der
Host dort schickt (`record_shift` in `capture.c`); „Vermutung“ heißt, dass er auf dieser Version nie gemessen wurde.

| Firmware | Host startet | Bild H.264 | HEVC | HDR | Modi über / unter 1080p | Bitrate | Ton Stereo | Raumklang | Eingabe | App | Nachweis |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 4.03, Datensatz `0x230` | Bericht | Bericht (Windows, 1080p60, 320 und 389 s; mit 1.0.0-rc.2 zehn Streams ohne fehlendes Bild) | deaktiviert | deaktiviert | über: 4K nur mit Schalter, Bericht (Sonde, Issue 100: 3840x2160 mit 60 fps, H.264; Testbuild, Log: Stream 437 s, 0 fehlende Bilder), 1440p gibt es nicht (1080p60 geliefert). Unter: Bericht (720p60 mit dem Schalter) | Bericht (Sonde: Rate-Felder wirken, 3/20/50 verlangt, 3,9/11,1/34,1 geliefert; „150 Mbit/s“: 99 bis 119 Mbit/s gesendet) | Bericht | ungeprüft | Bericht (virtuelles Pad, zehnmal von zehn sauber; einmal danach „its input reaches no one“) | ungeprüft | [PR 85](https://github.com/Darkatek7/ProsperoSunshine/pull/85), Issue 75 (Kommentar vom 15. Dezember 2026 zu 1.0.0-rc.2, `docs/firmware-4.md`) |
| 4.00 (`0x4000042`), ab RC2 `0x230` ungeprüft | Bericht (Diagnosebericht 0.5.0: `host ready`, Pairing) | geht nicht: `OpenVideo` `0x81950009` mit dem Datensatz von 9.60 (0.5.0), `0x81950001` mit dem von 13.00 (0.2.4) | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | Bericht (Diagnosebericht aus der App) | Issue 40, Nutzer mit Diagnosebericht |
| 7.00 (`0x7000044`, PS5 Slim), Datensatz von 9.60 (Vermutung) | Bericht (1.0.0) | Bericht (Diagnosebericht: 1080p60, 34 Slices je Bild, vier Streams von 15 bis 128 s, 0 fehlende Bilder) | ungeprüft | ungeprüft | ungeprüft | Bericht (keine Rate-Felder, QP 24/28 bei `0xac`) | Bericht (`OpenAudio` 0, `audio Start` 0) | ungeprüft | Bericht (Controller im Spiel; Controller-Tabelle „unsupported (mismatch)“, Profilkarten daher „Spectator only“) | ungeprüft | Issue 106, Nutzer mit Diagnosebericht |
| 8.40 (`0x8400005`), Datensatz `0x2c0` (Vermutung) | Bericht (Log 0.2.4: `host ready`, Pairing) | geht nicht: `OpenVideo` `0x81950008` mit dem Datensatz von 13.00 (0.2.4), Ressource 180 aktiv. Mit `0x2c8` (Testbuild `v0.3.1-fw840-1`) und `0x2c0` (ab 0.4.1) ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | Bericht (Log: `game audio via Avcap2`, ob Ton ankam, steht nicht da) | ungeprüft | ungeprüft | Bericht (App 01.000.015 installiert) | Issue 23, Nutzer mit Hostlog |
| 8.60 (`0x8600004`), Datensatz `0x2c0` (Vermutung) | Bericht (Diagnosebericht 0.6.6: Host läuft und streamt) | Bericht (Diagnosebericht: 1080p bei Ausgabe `0x10`, `OpenVideo` 0, `Start` 0, erstes Bild nach 10 ms mit 34 Slices; laut Nutzer Bild am iPad, am Fernseher mit Aussetzern, am PC nicht, was zu den 34 Slices und den Hardware-Decodern unter Windows passt, vom Nutzer nicht mit Software-Decodierung gegengeprüft) | geht nicht: der erste HEVC-Stream scheiterte am ersten Bild (`first frame rc=0xffffffff`), der Host nahm HEVC bis zum Neustart zurück; ob 8.60 `sceAvcap2ReadVideo2` fehlt, ist offen | ungeprüft | ungeprüft | Bericht (Diagnosebericht: keine Rate-Felder, QP 21/25 bei `0xac`) | Bericht (Diagnosebericht: `OpenAudio` 0, `audio Start` 0; laut Nutzer Ton) | ungeprüft | ungeprüft | Bericht (Diagnosebericht aus der App 01.000.027) | Issue 57, Nutzer mit Diagnosebericht |
| 9.60 (`0x9600004`, nicht Pro), Datensatz `0x2c0` | Bericht (Mitwirkender, Fork auf 0.4.1, Kernel-Log) | Bericht (Sonde; 1080p60 mit Moonlight für Android, Fork auf 0.3.4) | Bericht (Sonde 8 und 10 Bit; Stream im Spiel, Fork auf 0.4.1); im Host nur mit Schalter | Bericht (2 Minuten HEVC HDR im Spiel, Fork auf 0.4.0) | über: Bericht (Sonde: 1440p ja, im Spiel Rückfall auf 1080p); 2160p geht nicht: `0x81950008` bei `video out mode` `0x34`. Unter: Bericht (Sonde: 360p bis 720p) | Bericht (Sonde: keine Rate-Felder, QP in `0xac`/`0xb0` wirkt, `SetVideoBitrate` wirkungslos bis 12 Mbit/s, ab 16 Kanal weg) | Bericht (Stream mit Ton, Fork) | ungeprüft | Bericht (Controller, Fork; Trigger mit Artemis) | Bericht (die App sieht `/data` nicht; Brücke `FILE`/`INSTALL` im Fork geprüft, seit 0.4.1 im Host) | `STATUS.md` „Firmware-Sonde auf 9.60“, Issue 30, Mitwirkender mit Sondenbericht und Logs |
| 10.20 (`0x10200006`, Pro), Datensatz `0x2c8` | geprüft | geprüft (34 Slices je 1080p-Bild; Hardware-Decoder unter Windows zeigen kein Bild, Software geht) | geprüft (8 Bit) | geprüft | über: Bericht (Sonde: alle Modi bis 2160p liefern Bilder), im Host nur mit Schalter. Unter: geprüft | geprüft: keine Rate-Felder, der QP folgt der Bitrate (`encoder_qp.h`) | geprüft | ungeprüft | geprüft (Pads, Tastatur-Pad in GTA III) | geprüft | Archiv „HEVC auf Firmware 10.20“, „Modi unter 1080p auf Firmware 10.20“, „Quantisierer auf 10.x folgt der Bitrate“; `STATUS.md` „Debug-Build (Issue 28 …)“, „Tastatur-Pad nach dem Review von PR 20“ |
| 10.40 (`0x10400007`, nicht Pro), Datensatz `0x2c8` | Bericht (Diagnosebericht, Issue 2) | Bericht (Sonde; Mitwirkender streamte rund zwei Stunden über Tailscale) | Bericht (Sonde 8 und 10 Bit; Nutzer in Issue 2 streamt HEVC); im Host nur mit Schalter | Bericht (Mitwirkender: HEVC HDR blieb nach einer Weile hängen, Ursache offen) | Bericht (Sonde: alle zwölf Modi von 360p bis 2160p); im Host nur mit Schalter | Bericht (Sonde: QP in `0xc4`/`0xc8` wirkt, `SetVideoBitrate` beendet den Kanal mit `0x80c78000`) | Bericht (Sonde: PCM und Opus) | ungeprüft | ungeprüft | Bericht (Diagnosebericht, Autoload) | `STATUS.md` „Firmware-Sonde auf 10.20 und 10.40“; Archiv „Berichte von Testern zu 0.1.7“; Issue 2 |
| 11.20 (Slim), Datensatz `0x2e0` | Bericht: startet bei einem Nutzer (Issue 37), bei einem anderen nicht, ohne Log (Issue 51, geschlossen ohne Diagnosebericht) | Bericht (Issue 37: H.264 1080p an einem Fire TV Stick, zu Hause und über Tailscale, mit `sunshine.log`) | ungeprüft | ungeprüft | über: ungeprüft. Unter: Bericht (Issue 37, Log: `requested 1280x720@30, delivering 1280x720@30`) | Bericht (Issue 37, Logs: der Encoder hält die Bitrate, die der Host setzt) | Bericht (Issue 37: über Tailscale zuerst kein Ton, weil das Relay von ps5-tailscale den Ton nach einem Portfehler verwarf; seit 0.6.6 vom Host umgangen, laut Nutzer Ton) | ungeprüft | Bericht (Issue 37: Eingaben kommen an) | ungeprüft | Issues 37 und 51, Nutzer mit `sunshine.log` (37) und ohne Log (51) |
| 11.40 (`0x11400005`), Datensatz `0x2e0` | Bericht (Diagnosebericht, Issue 24; Diagnoseberichte 0.6.6, Issue 61) | Bericht (Issue 24: streamt laut Nutzer, nachdem ps5-tailscale UDP 47999 nicht mehr hielt; Issue 61: H.264 1080p60 mit 17430 kbit/s, Ton und Eingabe laut Nutzer in Ordnung, Diagnosebericht 0.6.6) | Bericht (Issue 61: 8 Bit 1080p `variant=minimal`, `rc=0`, erstes Bild mit 1 Slice. Am PC (Moonlight 6.2.0 unter Ubuntu 24.04, Codec von Hand auf HEVC; auf Automatisch nahm Moonlight H.264, das dieser PC mit etwa 9 fps zeigte): 60,3 fps ein und decodiert, 59,8 dargestellt, 11 ms Decodierzeit, 0 % verworfen, Host-Latenz 17–19 ms, also stimmt der Stempel bei `0x58`. Am Google TV (Moonlight 12.2) stockend, Ursache offen) | ungeprüft | über: Bericht (Issue 61: 1440p H.264 mit 30988 kbit/s bei Ausgabe `0x138` am 4K-Fernseher, laut Nutzer in Ordnung; `RUNNING` für 182 erst nach 5950 ms, ein Start um etwa 6 s später als bei 1080p). Bei Ausgabe 1080p (`0x10`) geht es nicht: `OpenVideo` `0x81950008`, Rückfall auf 1080p. Unter: ungeprüft | ungeprüft | Bericht (Issue 61: Opus 2 Kanäle) | ungeprüft | Bericht (Issue 61: Controller laut Nutzer in Ordnung) | Bericht (Diagnosebericht aus der App `01.000.027`) | `STATUS.md` „Belegter Steuerport“, Issues 24 und 61 |
| 12.20, Datensatz `0x2e0` (Vermutung) | Bericht (Bildschirmfoto der App: Host 0.6.10 streamt) | ungeprüft (der Client nahm HEVC) | Bericht (Diagnosebericht 0.6.10, mit Schalter: fünf Streams HEVC 1920x1080@60 bis 97 s, je `missing_frames=0`; der Nutzer nennt Bild und Ton über etwa 5 Minuten in Ordnung) | ungeprüft | ungeprüft (1440p verlangt, 1080p geliefert: der Schalter für 1440p und 4K war aus) | ungeprüft | Bericht (Log: `game audio via Avcap2, 2 channels`; der Nutzer nennt den Ton in Ordnung) | ungeprüft | Bericht (Log: ein virtuelles Pad, Tastatur-Pad und Maus angemeldet; ob das Spiel sie nahm, steht nicht da) | Bericht (Diagnosebericht aus der App 01.000.034) | Issue 64, Nutzer mit Diagnosebericht; ein früherer Stream kam von außen über eine globale IPv6-Adresse (Bildschirmfoto) |
| 12.40 (`0x12400009`), Datensatz `0x2e0` | Bericht (Diagnosebericht, Host 0.6.6: `host ready`; beim Bericht lief kein Host, `sunshine.log` und `host_diag.log` vom 15. November) | Bericht (Diagnosebericht: 1080p60 mit 6 Mbit/s und 1440p60 mit 25 Mbit/s öffnen mit `rc 0`) | Bericht (Diagnosebericht: 8 Bit 1440p60 und 10 Bit 2160p60, `variant=minimal`, `OpenVideo` 0; Wiederöffnungen nach `0x81950009` gehen); im Host nur mit Schalter | Bericht (Diagnosebericht: Schalter `ok, rc 0 (minimal)`; 10 Bit 2160p60 mit 63 Mbit/s rund 48 min im Stream, bis die Konsole den Kanal mit `0x81950009` entzog) | über: Bericht (Diagnosebericht: Schalter `ok, rc 0 (standard)`, 1440p und 2160p öffnen, `video out mode` `0x13c`). Nach drei Entzügen (`0x81950009`) in 8,6 s lehnte `OpenVideo` die Wiederöffnung in 4K alle fünf Wiederholungen lang (sechs Aufrufe, rund 200 ms) mit `0x81950008` ab, der Stream endete (`capture output refuses resolution`). Unter: ungeprüft | Bericht (Diagnosebericht: 62988 kbit/s beim Öffnen von 2160p, 25388 bei 1440p) | Bericht (Diagnosebericht: `OpenAudio` und `audio Start` mit `rc=0`; in einem Lauf `0x80020003` bei `audio Stop`, `audio Close` und jedem neuen `OpenAudio`) | ungeprüft | ungeprüft | Bericht (Diagnosebericht aus der App 01.000.028; `autoload.txt` und `pldmgr_config.txt` für die App nicht lesbar, Modus `0600`, Besitzer root) | Issue 62, Diagnosebericht |
| 12.70 (`0x12700001`), Datensatz `0x2e0` | Bericht (Diagnosebericht 0.2.3) | ungeprüft (der Client nahm HEVC) | Bericht (Diagnosebericht: Schalter, `variant=minimal`, `rc=0`, erstes Bild; Nutzer: „fast fehlerfrei“) | ungeprüft (Schalter an, nicht versucht) | über: ungeprüft (1440p verlangt, ohne Schalter 1080p geliefert). Unter: ungeprüft | Bericht (44,6 Mbit/s beim Öffnen; 150 nicht versucht) | Bericht (Log: `game audio via Avcap2`, Opus 2 Kanäle) | ungeprüft | ungeprüft | Bericht (Diagnosebericht aus der App) | Issue 17, Nutzer mit Diagnosebericht |
| 13.00 (`0x13000040`), Datensatz `0x2e0` | geprüft | geprüft | geprüft | geprüft | geprüft (640x360 bis 4K; im Spiel verweigern manche Titel den großen Modus) | geprüft (bis 150 Mbit/s) | geprüft | geprüft nur der Weg (5.1/7.1-Stream); die Konsole im Test gibt Stereo aus, Inhalt ungeprüft | geprüft | geprüft | `STATUS.md` „Kurzfassung“ und die Release-Einträge; Archiv „Modi unter 1080p (2026-11-02, 13.00)“, „HDR“; „Raumklang folgt einem breiteren Stream“ |
| 13.40 (`0x13400002`, Slim Digital), Datensatz `0x2e8` | Bericht (Log) | Bericht (Testbuild `0.3.1-fw1340-1`: `OpenVideo` 0, `Start` 0, Bild auf Android) | ungeprüft | ungeprüft | ungeprüft | ungeprüft | Bericht (Log: `OpenAudio` 0, `audio Start` 0) | ungeprüft | ungeprüft | Bericht (nur zum Pairing benutzt) | Issue 14, Nutzer mit Log; `STATUS.md` „Berichte nach 0.3.1“ |
| 13.42 (`0x13420000`), Datensatz von 13.60 (wie alles ab 13.40) | Bericht (Host 0.9.4; Firmware unverifiziert, Aufrufe der ResourceArbitrator über NID gefunden) | Bericht (1080p60 mit Ton; Ausgabemodus `0x13c`; ein Aufnahmeverlust nach etwa 49 s, in 1,9 s neu geöffnet, `OpenVideo` dafür 13-mal wiederholt, solange der Ausgabemodus 0 war) | ungeprüft | ungeprüft | ungeprüft | ungeprüft | Bericht (Ton im Stream) | ungeprüft | ungeprüft | Bericht: mit 1 GiB Flexible Memory startete die App nicht (CE-105773-3), mit 512 MiB (ab 1.0.0-rc.3) startet sie. Pairing ging vorher über den Steuerport mit `control_lan` | Issue 87, Nutzer mit Log |
| 13.60 (`0x13600007`), Datensatz `0x2e8` | Bericht (Diagnosebericht) | Bericht (ab 0.1.5 „confirmed working“) | Bericht (Pro: 10 Bit 1080p `variant=minimal`, `rc=0`) | Bericht (Nutzer: 4K HDR mit 150 Mbit/s am 4K-Fernseher, ohne Bericht) | über: geht nicht bei Ausgabe 1080p: `OpenVideo` `0x81950008` bei `video out mode` `0x10` (Rückfall auf 1080p); am 4K-Fernseher 4K laut Nutzer und laut Diagnosebericht (Issue 1, 3. November: Schalter HDR und 1440p/4K `ok, rc 0 (minimal)`, HEVC 10 Bit 3840x2160@60 beim dritten Versuch offen, die ersten zwei scheiterten nach 2 s an `RUNNING`; seit 0.2.3 wartet der Host bis zu 6 s). Unter: ungeprüft | Bericht (150 Mbit/s laut Nutzer; fehlende Bilder bei 80 und 150 mit `min_log_level = verbose`) | Bericht (PR 16, Messung des Mitwirkenden) | Bericht: nur Stereo, Kanäle 2–11 exakt 0 bei 5.1-LPCM-Ausgabe, Fernseher meldet 2 Kanäle LPCM (Issue 18, Messung mit Rohdaten) | Bericht (DualSense, adaptive Trigger in Astro Bot, ohne Log) | Bericht (Diagnosebericht aus der App) | Issues 1 und 18, PR 16; Archiv „Berichte von Testern zu 0.1.7“; `STATUS.md` „Raumklang auf 13.60“ |
| 14.00 (`0x14000039`, PS5 und PS5 Pro), Datensatz `0x2e8` | Bericht (Diagnosebericht 1.0.0-rc.5: `host ready`, Pairing geht) | Bericht (PS5, Testbuild `1.0.0-rc.3-fw1423-1`: 1080p60 mit Bild; bis 1.0.0-rc.5 geht es nicht, `OpenVideo` lehnt `0x2e0` ab) | Bericht (PS5, mit Schalter: 8 Bit 1080p60, über 2 Minuten, 0 fehlende Bilder; die HEVC-Versuche der Sonde scheitern) | ungeprüft | über: Sonde mit H.264 bei Ausgabe 1080p `0x81950008`. Unter: Bericht (Sonde: H.264 360p, 540p, 720p) | ungeprüft | Bericht (Sonde: PCM und Opus liefern Pakete) | ungeprüft | ungeprüft | Bericht (Diagnosebericht aus der App) | Issue 98, mehrere Nutzer, Diagnosebericht und Sonde; `0x2e8` streamt auch auf der Pro (Testbuild, ohne Zahlen) |
| 14.10 (`0x14100003`, PS5), Datensatz `0x2e8`, sonst `0x2e0` | Bericht (Log, Testbuild `1.0.0-rc.3-fw1423-1`) | Bericht (1080p60, `OpenVideo` 0) | Bericht (mit Schalter: 8 Bit 1080p60, ein Stream 56 Minuten) | ungeprüft | ungeprüft | ungeprüft | Bericht (Log: `OpenAudio` 0, `audio Start` 0) | ungeprüft | Bericht (Log: Vibrationskanal öffnet) | ungeprüft | Issue 101, Nutzer mit Log. Zweiter Kanal: geht nicht, Profil 175 ohne Zuteilung, danach kein Stream mehr; auf 14.x aus |
| 14.20, 14.22, Datensatz `0x2e8` (Vermutung, wie 14.23) | ungeprüft (der Startcode ab 1.0.0-rc.4 kennt sie) | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | keiner |
| 14.23 (`0x14230000`, PS5 Pro), Datensatz `0x2e8` | Bericht (Testbuild `1.0.0-rc.3-fw1423-1`; bis 1.0.0-rc.3 startet der Host nicht) | Bericht (1080p60) | Bericht (mit Schalter: 1080p30, 4K30) | Bericht (mit Schalter: 10 Bit 4K30 und 4K60, `variant=minimal`, `rc=0`) | über: Bericht (4K60 mit Schalter). Unter: ungeprüft | Bericht (Ziel des Encoders 117,45 Mbit/s bei 150 verlangt, Spitze gesendet 114,27; 115 s, 0 fehlende Bilder) | ungeprüft | ungeprüft | ungeprüft | ungeprüft (Host ohne App; Pairing über `control_lan`) | Issue 95, Nutzer mit Zahlen, Moonlight unter Windows 11, 5-GHz-WLAN |
| 14.42 (`0x14420001`), Datensatz `0x2e8` | Bericht (Diagnosebericht, CI-Build von `26ab298`; der Startcode kennt sie ab 1.0.0-rc.5) | Bericht (Diagnosebericht: 1080p60, `OpenVideo` 0, `Start` 0; „works great“) | Bericht (Nutzer: HEVC, ohne Log; im Bericht war der Host noch ohne die Schalter gestartet und lieferte H.264) | ungeprüft | über: 1440p verlangt, 1080p60 geliefert (Fernseher mit 1080p) | Bericht (50 Mbit/s beim Öffnen; 119 verlangt) | Bericht (`OpenAudio` 0, `audio Start` 0) | ungeprüft | Bericht (Tastatur und Maus ohne Controller an der Konsole, Issue 102) | Bericht (Diagnosebericht der App) | Issue 98, Nutzer mit Diagnosebericht |
| 14.40 (PS5 Pro), Datensatz `0x2e8` (Vermutung, wie 14.42) | Bericht (1.0.0; der Startcode kennt sie ab 1.0.0-rc.5) | Bericht (1080p60 im Spiel, 59,99 fps, 0 % verloren) | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | Bericht (App installiert und gestartet) | Issue 95, Nutzer mit Zahlen |
| neuer als 14.42 | ungeprüft; laut Code des SDK endet der Host vor seiner ersten Zeile (unten) | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | ungeprüft | keiner |

Die übrigen 4.x-Versionen bekommen `0x230`. 8.x- und 9.x-Versionen bekommen denselben Datensatz wie 8.40 (`0x2c0`), 10.00 bis 10.60 den von
10.20, 11.x bis 13.20 den von 13.00, 13.40 bis 13.99 den von 13.60; keine davon ist berichtet.

## Clients

Dieselben Zustände, je Client. „geprüft“ heißt auch hier: auf der Konsole des Projekts (13.00) gemessen. Die meisten Zahlen
in `STATUS.md` stammen vom eigenen Testclient (`tools/moonlight/`, auf moonlight-common-c), der kein echtes Moonlight ist.

| Client | Zustand | Was | Firmware | Nachweis |
| --- | --- | --- | --- | --- |
| Moonlight für PC (Windows) | geprüft; Bericht (Mitwirkender, Messungen) | hier: Pairing und Stream, Rumble mit Xbox-Controller. Mitwirkender: H.264 mit Software-Decodierung, HEVC 8 und 10 Bit, HDR an einem HDR-Monitor, Tastatur und Maus; H.264 mit Hardware-Decodierung zeigt auf 10.x kein Bild (34 Slices) | 13.00; 10.20, 10.40 | Archiv „Kurzfassung vom 31. Oktober 2026“; PR 35; Issue 2, PR 6, PR 33 |
| Moonlight für Linux 6.2.0 | geprüft (Software-Decodierung, virtuelles Pad); Bericht (Mitwirkender) | hier: Konsolenmenüs, zwei Geräte zugleich, Rumble, Verlust ohne Keyframe. Mitwirkender: Tastatur-Pad, Profile; Nutzer auf 11.40: HEVC mit 60,3 fps. Hardware-Decoder ungeprüft | 13.00; 10.20, 11.40 | `STATUS.md` „Konsolenmenüs mit echtem Moonlight, PR 38“, „Verlust ohne Keyframe, Text im Hintergrund und echtes Moonlight“; PR 20, PR 38, Issue 61 |
| Moonlight für iOS (iPhone) | geprüft; Bericht (Mitwirkender) | hier: 4K verlangt, 3840x2160@60 geliefert, Größenwechsel mit Hardware-Decodierung. Mitwirkender: HEVC HDR, Modi unter 1080p über das Internet, Bildschirm-Controller und Bluetooth-Controller | 13.00; 10.20 | `STATUS.md` „Der Ausgabegröße folgen“; PR 8, PR 9, PR 33, PR 55 |
| Moonlight für Android | geprüft (Fire TV); Bericht (Mitwirkender, Nutzer) | hier: 4K60 HEVC HDR mit 117964 kbit/s an einem Fire TV. Mitwirkender: HEVC mit und ohne HDR am Telefon. Nutzer: H.264 auf 13.40; an einer Google-TV-Box (Moonlight 12.2) stockt HEVC 1080p60 bei 60 fps laut Anzeige, ein bekanntes Problem des Decoders in diesem Client | 13.00; 10.20, 11.20, 11.40, 13.40 | `STATUS.md` „Der Ausgabegröße folgen“; PR 8, PR 9; Issues 14, 37, 61 |
| Moonlight Web (moonlight-web-stream 2.10.0, Chrome) | geprüft | H.264 1080p, 30 s, 59 bis 60 fps, 0 verworfen, Ton. HEVC, Eingabe und ein TV-Browser ungeprüft | 13.00 | `STATUS.md` „Browser als Client über moonlight-web-stream“ |
| Artemis (Android) | Bericht (Mitwirkender; Nutzer) | HEVC mit Ton und DualSense über Bluetooth, adaptive Trigger; Rumble nur mit der Rumble-Emulation des Clients. Ein Nutzer auf 12.40 nennt es als seinen üblichen Client (welcher Client dessen 4K60-Stream führte, steht nicht da) | 9.60 (Fork), 12.40 | Issue 30, PR 35, Issue 62 |
| Moonlight auf einer Nintendo Switch | Bericht (Mitwirkender) | HEVC 720p60 mit 16 Mbit/s, vier Spieler im LAN | 10.20 | PR 6, PR 8, PR 9, Issue 11 |
| Moonlight auf einer PS Vita | Bericht (Mitwirkender, Hostlog) | 960x540 H.264 über das Internet, 5 min 40 s | 10.20 | PR 9, PR 12; Archiv „Titelwechsel im Stream unter 1080p“ |
| Steam Deck | ungeprüft | nur seine Modi mit dem Testclient (1280x800@60/90) | 13.00 | `STATUS.md` „Verlust ohne Keyframe, Text im Hintergrund und echtes Moonlight“ |
| Moonlight für macOS | Bericht (Nutzer) | H.264 und HEVC 8 Bit 1080p60; Eingabe und Ton nicht genannt | 14.00 | Issue 98 |
| Shield, Apple TV, ChromeOS | ungeprüft | kein Bericht | | keiner |

## Was vor dem Host scheitern kann: das SDK

Der Host ist mit dem PS5 Payload SDK v0.45 gebaut (Image `prosperosunshine-sdk:v0.45`); der Startcode kommt ab 1.0.0-rc.4 aus
einem neueren Stand des SDK (`SDK_CRT_COMMIT` in `scripts/Dockerfile`, Issue 95). Dieser Startcode (`__crt_start` in
`crt1.o`) holt vor `main` die Kernel-Offsets der Firmware (`__kernel_init`). Kennt er die Version nicht (Schlüssel
`Version & 0xffff0000`), gibt `__kernel_init` −78 zurück und der Payload endet, bevor das Kernel-Log eingerichtet ist: keine
Zeile im Kernel-Log, kein `host_diag.log`. Die App meldet dann nur, dass der Host nicht innerhalb von 30 s hochkam. Gelesen
im Disassemblat von `crt1.o` aus dem Image, nicht auf einer Konsole beobachtet.

Der Startcode von v0.45 (bis 1.0.0-rc.3) kennt die folgenden Versionen, der von 1.0.0-rc.4 dazu 14.20, 14.22 und 14.23, der ab
1.0.0-rc.5 auch 14.40 und 14.42: 1.00, 1.01, 1.02, 1.05, 1.10, 1.11, 1.12, 1.13, 1.14, 2.00, 2.20, 2.25, 2.26, 2.30, 2.50, 2.70, 3.00,
3.10, 3.20, 3.21, 4.00, 4.02, 4.03, 4.50, 4.51, 5.00, 5.02, 5.10, 5.50, 6.00, 6.02, 6.50, 7.00, 7.01, 7.20, 7.40, 7.60, 7.61,
8.00, 8.20, 8.40, 8.60, 9.00, 9.05, 9.20, 9.40, 9.60, 10.00, 10.01, 10.20, 10.40, 10.60, 11.00, 11.20, 11.40, 11.60, 12.00,
12.02, 12.20, 12.40, 12.60, 12.70, 13.00, 13.20, 13.40, 13.42, 13.60, 14.00, 14.10. Alle Versionen der Matrix sind dabei; 11.20
nutzt dieselben Offsets wie 11.00, 11.40 und 11.60.

Danach kann der Startcode noch scheitern, wenn eine Systembibliothek oder ein importiertes Symbol fehlt („Unable to load“,
„Unable to resolve“); das steht im Kernel-Log, aber nicht in `host_diag.log`, weil `main` nicht erreicht wird.

## Nächste Schritte je Firmware

- **4.00 (Issue 40):** Der Datensatz von 9.60 kommt am Validator vorbei (kein `0x81950001` mehr), `OpenVideo` meldet dann
  `0x81950009` (laut `docs/re/avcap2-exports.md`: Kanal beendet oder entzogen), bei allen vier Versuchen in 11 s, mit und
  ohne die Slice-Felder. Das ist kein Layout-Fehler im Sinn
  des Validators; welcher Zweig es ist, sagt nur die Sonde. Nächster Schritt: ein Lauf von `firmware_probe.elf` (Phasen
  `symbols`, `layout`, `purposes`), Bericht ins Issue. Ohne den keine Codeänderung.
- **8.40 (Issue 23):** Auf beide Testbuilds (`0x2c8`, dann `0x2c0` ab 0.4.1) kam keine Antwort. Nächster Schritt: ein
  Stream mit 0.6.0 und `host_diag.log`; scheitert er, ein Lauf der Sonde.
- **8.60 (Issue 57):** H.264 am PC mit Software-Decodierung; für HEVC ein Diagnosebericht mit einem Host ab 0.6.7, der
  sagt, ob `sceAvcap2ReadVideo2` fehlt.
- **9.60 (Issue 30):** Der Mitwirkende testet die Releases. Offen: ein Bericht mit dem unveränderten Host (bisher nur der
  Fork), die Webseite, die Abschaltungen der Konsole. Danach Checkliste Schritte 8 und 9 (`docs/firmware-porting.md`).
- **10.20:** Modi über 1080p mit Schalter im Spiel; Slices unter H.264 (34, über dem, was Windows-Decoder nehmen).
- **10.40:** Bericht mit dem aktuellen Host im Spiel; Eingabe; der Hänger bei HEVC HDR.
- **11.20 (Issues 51 und 37):** Der Ton aus Issue 37 ist geklärt (Relay von ps5-tailscale, seit 0.6.6 umgangen). Offen:
  HEVC, HDR und Modi über 1080p mit Schalter und Diagnosebericht; Issue 51 (Host startet nicht) ist ohne Diagnosebericht
  geschlossen.
- **11.40 (Issue 61):** 4K und HDR, HEVC über 1080p, und ob die 6 s bis `RUNNING` bei 1440p und 4K immer kommen.
- **12.20 (Issue 64):** H.264, HDR und die Modi über 1080p.
- **12.40 (Issue 62):** `sunshine.log` der Streams, ein Diagnosebericht direkt nach einem Boot ohne Host (der im Bericht lief nicht) und das
  Kernel-Log eines solchen Boots. Offen sind Eingabe, Raumklang und Modi unter 1080p.
- **14.10 (Issue 101):** ob ein Neustart der Konsole die belegte Aufnahme löst und ob der zweite Kanal immer scheitert, mit und ohne Vibration.
- **14.00 (Issue 98):** Ton und Eingabe im Stream, HDR, 1440p und 4K, längere Sitzung.
- **14.42 (Issue 98, 104):** 4K an einem Fernseher, der es kann. HEVC HDR mit 1440p60 ist durch Logs aus Issue 104 belegt.
- **14.20, 14.22:** kein Bericht. Erster Schritt wäre ein Stream mit Diagnosebericht.
- **14.40 (Issue 95):** HEVC, HDR, 1440p und 4K.
- **7.00 (Issue 106):** der Code der Controller-Tabelle dort (`table_code_matches` in `profile_seat.c`), HEVC mit Schalter.
- **14.23 (Issue 95):** Eingabe, Ton, Modi unter 1080p, längere Sitzung.
- **12.70:** H.264, HDR und 1440p/4K mit Schalter, jeweils mit Diagnosebericht.
- **13.40:** Eingabe, HEVC mit Schalter, längere Sitzung.
- **13.42 (Issue 87):** Eingabe, HEVC, ob der Ausgabemodus 0 nach dem Verlust bei jedem Wiederöffnen so lange dauert.
- **13.60 (Issue 18):** Raumklang braucht ein Ausgabegerät, das 6 oder 8 Kanäle LPCM meldet; ohne das keine Änderung am
  Host. Modi über 1080p mit Diagnosebericht an einem 4K-Fernseher.
- **Neuer als 14.42:** erst ein Startcode, der die Version kennt. Bis dahin kann der Host dort nichts loggen; die App könnte es
  anhand der Firmware selbst sagen (noch nicht umgesetzt).
