# Haptik als Rumble

Spiele für die PS5 steuern den DualSense über einen Audio-ähnlichen Haptik-Kanal und setzen die klassischen Motoren vermutlich nicht
(`pad-output.md`). Moonlight hat dafür keinen Kanal, aber die zwei Motoren. Der Host liest deshalb mit `haptic_mode` in
`sunshine.conf` während eines Streams `sceAvcap2ReadHaptic` und gibt den Pegel als Rumble weiter
(`poll_haptics` in `src/sunshine/input_ps5.cpp`, `src/platform/ps5/haptic_envelope.hpp`).

Ab Werk ist `haptic_mode` nach 1.0.0-rc.4 `native`, davor war es aus: Vibration soll ohne Einstellung da sein wie an der Konsole
(Wunsch eines Nutzers, Entscheidung des Besitzers, 26. Dezember 2026). `off` schaltet sie ab; ein Tippfehler gilt als `off`.

## Wellenform zum Client (`haptic_mode = native`, mit echtem Client von uns nicht geprüft)

Der Beitragende, der es gebaut hat, nutzt es nach eigener Angabe täglich mit Delos und Nightjar; ein Lauf auf unserer Konsole
mit Paketmitschnitt steht aus.

Vibepollo (ein Sunshine-Fork für Windows und Linux) hat eine Erweiterung, die die Haptik selbst zum Client bringt, festgelegt in
`src/ControllerHaptics.h` von Nonary/moonlight-common-c: Steuermeldung `0x5601`, verschlüsselt wie die anderen, aber
unzuverlässig auf ENet-Kanal 8. Inhalt nach dem Kopf: Version 1, Format 1 (48 kHz, 16 Bit, Stereo), Controller, Folgenummer,
Zahl der Frames (240, also 5 ms), reserviert 0, dann die Samples links und rechts, alles Little Endian. Der Client verlangt sie
mit Bit `0x04` in `x-ml-general.featureFlags` und je Controller mit Fähigkeit `0x8000` in der Ankunftsmeldung. Das gepinnte Sunshine
liest beides schon, nutzt es aber nicht.

Der Kanal der Konsole hat 3 kHz, die Rate, die ein DualSense über Bluetooth bekommt; auf der Leitung stehen 48 kHz. Mit
`native` macht der Host aus jedem Paket 16 Bit (mit `haptic_strength`), aus jedem Sample 16, linear zum nächsten verbunden, und
daraus Blöcke zu 240 Frames (`src/input/haptic_pcm.hpp`). Ein Paket ergibt 1024 Frames, gut vier Blöcke. Gesendet wird einer
je 5 ms aus der Steuerschleife (Sunshine-Patch 0054), denn Nightjar hält höchstens 960 Frames (20 ms) vor und leert seine
Schlange, wenn mehr kommt oder ein Block älter als 20 ms ist (`DualSenseHapticsQueue.java`, `controller_audio.rs`); ein ganzes
Paket auf einmal wäre jedes Mal verworfen worden. Nach einer Stockung gehen höchstens zwei Blöcke zusammen, mehr als drei Pakete
Rückstand fallen weg. Stille nach den letzten vier Blöcken geht nicht hinaus. Wann ein Client danach wieder Rumble spielt,
entscheidet sein Renderer: Nonarys moonlight-qt (`dualsensehaptics.cpp` bei 93c43e7) 60 ms nach dem letzten Ton, über USB wie
über Bluetooth (gelesen im Review von PR 79).

**Transport.** Ein Block ist verschlüsselt 1000 Byte groß, mehr als ENets MTU von 900 Byte, und geht daher in zwei Fragmenten.
Der Host schickt ihn mit `ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT` als unzuverlässige Fragmente: zuverlässige hielten nach einem
verlorenen Fragment die neueren Blöcke auf Kanal 8 zurück und ließen sie nach der Wiederholung gesammelt los. ENet schickt nach
65535 unzuverlässigen Paketen auf einem Kanal eines zuverlässig und zählt dann neu (`enet/peer.c`), bei Dauerton etwa alle
5,5 Minuten ein Block.

**Eigener Puffer.** Die Wellenform geht nicht durch Sunshines Rückmeldeschlange (32 Einträge, die bei Überlauf ganz geleert
wird und damit auch Rumble, Trigger, Lichtleiste und Bewegungsanfragen verlöre). Jede Sitzung, die das Bit `0x04` setzt, hat
eigene `Waveforms`: je Controller-Nummer einen Taktgeber, in den der Haptik-Thread jedes Paket mit seiner Lesezeit legt und aus
dem die Steuerschleife die fälligen Blöcke nimmt. Begrenzt ist er auf 64 ms; älter als 100 ms ab dem Lesen geht kein Sample
hinaus (ein gesunder Strom liegt bei einem Paket, 21 ms, plus höchstens den 64 ms, die der Taktgeber hält, wenn die Uhr der
Konsole vorgeht). Was eine Stockung länger aufhielt, fällt weg, statt später als frisch zu kommen.

**Schnitte.** Was für einen Empfänger wartet, geht nicht mehr hinaus, sobald sich ändert, wohin oder wie die Wellenform geht:
bei Weitergabe und Rücknahme des Controllers, wenn ein Pad geht, wenn ein gehaltener Pad an einen neuen Stream gebunden wird,
wenn sich `haptic_mode` oder `haptic_strength` im laufenden Betrieb ändert, und wenn der Kanal länger als 50 ms kein Paket
brachte (sonst kämen der Rest des Pakets davor und der Übergang von dessen letztem Sample nach der Pause). Die Folgenummer je
Controller steigt dabei weiter und überspringt eine Nummer: Nonarys Renderer verwirft laut Review von PR 79 einen Block, der
nicht neuer ist als der letzte, und beginnt nach einer Lücke seine Vorgeschichte neu (von uns nicht nachgelesen; für jeden
Client sieht die übersprungene Nummer aus wie ein verlorener Block, den ein unzuverlässiger Kanal ohnehin verkraften muss).

**Wer sie bekommt.** Wie beim Rumble nur der Client, der gerade das Host-Pad fährt (sein eigener oder ein Gast, an den es
weitergegeben ist), und nur, wenn alles zutrifft: `haptic_mode = native`; der Controller nannte Fähigkeit `0x8000` in der
Ankunftsmeldung des Streams, an den der Platz jetzt gebunden ist (ein gehaltener Pad verliert sie mit dem Wechsel und bekommt
sie erst mit der neuen Ankunft wieder); die Sitzung setzte `0x04`; ihr Steuerstrom ist mit Control v2 verschlüsselt (Protokoll
13 mit `SS_ENC_CONTROL_V2`; ohne ginge die Meldung in der älteren Rahmung, oder die ältere Verschlüsselung mit 8-Bit-Zähler im
IV wiederholte sich bei 200 Meldungen je Sekunde binnen etwa einer Sekunde) und der ENet-Peer hat Kanal 8. Fehlt eines der
letzten beiden, sagt das Log es einmal je Sitzung, und der Client bekommt den Kanal als Rumble. Wer die Wellenform bekommt,
bekommt den Kanal nicht zusätzlich als Rumble; das klassische Rumble eines Spiels bleibt. Ein zweiter Spieler mit eigenem Pad
bekommt weder das eine noch das andere, der Kanal gehört der ganzen Konsole. Das Log nennt, welcher Pad die Wellenform bekommt.

Clients (Stand Dezember 2026, aus den Quellen): Nightjar (Android und macOS nur mit DualSense am USB-Kabel, ab Werk aus),
Delos (Android, USB) und Nonarys moonlight-qt (Windows und Linux, USB und Bluetooth; auf macOS ohne Haptik). ProsperoLight
(eine PS5 als Client, Stand 27dde0d vom 25. Dezember 2026, gelesen, nicht geprüft): nennt `0x04` und `0x8000`, sobald sein
Haptik-Port offen ist, prüft Version, Format und Folgenummer wie Nonarys Client und verwirft seinen Vorrat nach einer Lücke. Es
nimmt auch den Controller-Lautsprecher als `0x5602` an (Merkmal `0x08`, Fähigkeit `0x4000`, eine Ankunftsmeldung mit 20 Byte,
Blöcke bis 240 Frames); den schickt der Host noch nicht.

## AudioOut2-Ports (Bericht aus Issue 94, hier nicht gemessen)

GTA 6 (PPSA38500, 01.002.001) gibt Haptik und Controller-Lautsprecher laut Melder über AudioOut2-Ports aus: Typ 3 Lautsprecher (256
Frames Mono, Float, 48 kHz), Typ 6 Vibration (256 Frames Stereo). Das Spiel fragt `sceAudioOut2PortGetState` ab und füllt die Puffer
mit Nullen, solange die Ports nicht `output = 4` (Controller) melden. Der Melder hat die Antwort im Spielprozess geändert, danach
kamen echte Samples. Unser Kanal `ReadHaptic` blieb bei GTA 6 stumm.

Vergleich des Melders vom 23. Dezember 2026 (Firmware 12.20, eine Konsole, nur GTA 6; `output` steht bei `+0`):

| Controller | Typ 3 (Lautsprecher) | Typ 6 (Haptik) |
|---|---|---|
| keiner, kein Stream | `0x81` | `0` |
| virtuelles Pad des Hosts, im Stream | `0x81` | `0` |
| echter DualSense an der Konsole, kein Stream | `0x84` | `4` |

- Für diese Ports sieht das virtuelle Pad aus wie kein Controller. Woran die Konsole das festmacht, ist offen.
- `ReadHaptic` trägt die Samples, sobald das Spiel welche liefert: ohne den Eingriff 3096 Pakete in 66 s, keins mit Signal; mit ihm
  1154 von 1154 Paketen in 24,6 s mit Signal, und der Host schickte sie über `0x5601`. Für Haptik braucht es also keinen zweiten Weg,
  nur ein Pad, das die Konsole als Ausgabe für diese Ports nimmt. Für den Lautsprecher sagt das nichts.

Astro's Playroom und Teardown füllen den Kanal auch mit dem virtuellen Pad (unten); sie fragen den Zustand vermutlich nicht ab.

## Controller-Lautsprecher (Issue 68): auf einer normalen PS5 nicht zu holen

Stand 26. Dezember 2026, Firmware 13.00:

- **Avcap2 lehnt ab (gelesen, nicht aufgerufen).** `SceAvCapture` öffnet `PadSpk` nur mit Encoder 8, und nur wenn
  `sceKernelIsCronos()` nicht 0 ist, sonst `0x81950001`. Das ist vermutlich Sonys Hardware fürs Cloud-Gaming. Auf der
  Testkonsole gibt der Aufruf 0.
- **Den Ring dahinter gibt es nicht (gemessen, `padspk_probe.elf`).** Der Dienst kopiert nur aus Ringen im gemeinsamen Speicher,
  die `orbis_audiod` füllt; `libSceAudioOut` bildet sie über die Nummer ab (`cYDvFPDrl6g(id, &adresse, &größe)`, nur lesend). Die
  Nummern 0 bis 3 und 5 bis 7 gehen auf und laufen, 8 (`shm_acap.padspk`) und 4 geben `0x8026800f`. Dasselbe mit laufendem
  Stream, dem virtuellen Pad des Hosts und Astro's Playroom im Vordergrund, während die Haptik-Ringe 6 und 7 Signal trugen.
  Nicht geprüft: mit einem echten DualSense an der Konsole und auf anderer Firmware.
- **Übrig** blieben Eingriffe in `orbis_audiod` oder in den Prozess des Spiels. Beides kommt nicht in den Host (Issues 41, 94).

Die Leitung wäre da: Vibepollos `0x5602`, das ProsperoLight schon annimmt (oben).

## Gemessen auf 13.00

Vom Maintainer mit `haptic_mode = rumble` (Review von PR 35): `OpenHaptic 0 2 2 <RA-Id> flag=0 rc=0`, `haptic Start rc=0`, etwa 0,3 s nach
dem Pad. `ReadHaptic` lieferte wie auf 9.60 47 Pakete je Sekunde zu 2048 Byte, ohne Fehler und ohne `haptic_blocked`; beim Ende des Streams
kamen `haptic Stop` und `haptic Close` mit `rc=0` vor Video. Mit echtem Moonlight unter Windows und einem Xbox-Controller war Teardown
spürbar (Spitzen bis zum Deckel 112/128). GTA III DE blieb auf dem Kanal still und setzt stattdessen die klassischen Motoren (bis 40/255),
die `MotorChoice` durchreicht.

Mit dem Testclient (Debug-Builds aus dem Speicher, `rumble pad=…`-Zeilen des Clients, 2026-11-22 und 23):

- **4K HEVC bei 80 Mbit/s** (Rauschseite im Browser, Ausgabe 60 Hz), je 90 s mit offenem und geschlossenem Kanal: zweimal offen,
  dreimal zu, in allen fünf Läufen 0 fehlende Bilder und kein `PS5 capture lost`.
- **Nur das Pad des Hosts:** Teardown mit zwei Pads, der Feuerlöscher abwechselnd von Pad 0 und Pad 1 bedient. Pad 0 bekam den Rumble,
  Pad 1 keine einzige Zeile, auch während Teardown Pad 1 folgte. `haptic_strength` 50 und 200 galten mitten im Stream; die Spitzen
  48, 32 und 96 von 255 entsprechen der Rechnung, die Deckel wurden nicht erreicht.
- **Flackern:** Nach dem ersten Sprühen schaltete der große Motor bis zum Ende des Streams alle 10 ms zwischen 0 und 16, etwa 100
  Meldungen je Sekunde an den Client. Ein schwaches, anhaltendes Signal fiel zwischen zwei Paketen (21 ms) unter die Schwelle und kam
  mit dem nächsten wieder. Seitdem fällt der Pegel einmal je Paket und hält in den Ticks dazwischen (unten).
- **Astro's Playroom** setzt die klassischen Motoren nicht: Mit `haptic_mode` aus kam beim Laufen weder Rumble noch eine
  `motors`-Zeile, mit `rumble` 324 Schritte je 75 s. Alt (je Tick fallend) gegen neu (je Paket fallend), je zwei Läufe je Szene:

  | Szene | Wechsel ≤10 ms nacheinander | Aus und wieder an | Länge der Pulse |
  |---|---|---|---|
  | Laufen, je Tick fallend | 704, 783 | 0, 0 | 41, 41 ms (Median) |
  | Laufen, je Paket fallend | 0, 0 | 0, 0 | 41, 42 ms |
  | Sprung und Schlag, je Tick | 64, 83 | 1, 0 | lange Klicks 286, 290 ms |
  | Sprung und Schlag, je Paket | 0, 0 | 0, 0 | lange Klicks 275, 276 ms |
  | gehaltener Trigger (Textur 16 bis 48 von 255), je Tick | 2299, 2287 | 19, 16 | ein Halten von 1,5 s in Stücken von 752, 812 ms |
  | gehaltener Trigger, je Paket | 1, 1 | 0, 0 | ein Stück, 1511, 1517 ms |

  Die Textur kommt auf der Seite „Adaptive Triggers“ der Controller-Demo im Titelmenü, solange ein Trigger gehalten wird. Je Paket
  fallend schickt der Host 38 bis 54 % weniger Meldungen; Klicks bleiben so lang wie das Signal des Spiels.
- **Beenden mit offenem Kanal** (`QUIT`): `haptic Stop` und `haptic Close` mit `rc=0` nach dem Ton und vor der Aufnahme, `exit_value=0`,
  kein `haptic_blocked`. Der nächste Host und sein Stream liefen normal, mit `rumble` wieder mit offenem Kanal.

## Gemessen auf 9.60

`sceAvcap2OpenHaptic(h**, cfg*0x18, u8)` öffnet mit dem Aufbau des ersten Blocks der Audio-Konfiguration: Größe `0x18`, Art 0, Zweck 2,
Encoder 2, RA-Id, Flag 0. Encoder 0 und 1 geben `0x81950001`. Danach endete der Host dreimal Millisekunden später, ohne dass ein Paket
im Log stand, ohne die Stelle zu zeigen.

Seitdem laufen Öffnen und Lesen in `ps_haptic_guarded`, und `haptic_attempt` legt `haptic_blocked` an, wenn der Host mit offenem Kanal
stirbt; ein Fehler im Aufruf legt sie direkt an. Beide Dateien liegen unter `platf::appdata()`, also in `/data/prosperosunshine/`. Solange
`haptic_blocked` da ist, bleibt der Kanal zu; der Host sagt es einmal im Log, sobald er ihn öffnen würde. Wer die Datei löscht oder
die Sperre in der App oder auf der Webseite aufhebt (`HAPTICS CLEAR`), lässt ihn es wieder versuchen; nach einem Fehler im Aufruf erst nach
einem Neustart des Hosts.

Der Fehler war die Signatur. Der Code zeigt `sceAvcap2ReadHaptic(h, buffer, header, flags)`: Die Funktion ruft den gemeinsamen Ring-Reader
mit `buffer + 8`, Kapazität `0x800`, `header`, Headergröße `0x18` und `flags`. Mit der Form von `ReadAudio` wurde die Kapazität `0x10000`
zum Header, und der Lesezugriff schlug bei Adresse `0x10000` fehl (Signal 11).

In 2 Minuten 40 Sekunden Uncharted mit `min_log_level = debug` standen Trigger-Blöcke, aber keine Motorwerte im Log.

Danach kamen Daten, auch mit einem virtuellen Pad und mit Encoder 2: 47 Pakete je Sekunde zu 2048 Byte, also Float Stereo, kein Opus
(`opus_decode` meldete ein ungültiges Paket). Nur die ersten 64 Frames eines Pakets sind Samples, der Rest ist Füllung: In allen 381 aktiven
Paketen eines Mitschnitts lag die ganze Energie im ersten Viertel. 64 Frames bei 47 Paketen je Sekunde sind 3 kHz, die Rate der
Bluetooth-Haptik des DualSense. Beide Kanäle sind fast gleich. Es gibt Klicks von 20 bis 40 ms und Abklingen über 1 bis 2 s mit Spitzen um 0,8.

Die ersten Fassungen hielten alle 256 Frames für Samples, also 12 kHz. Das zerhackte die Wellenform 47-mal je Sekunde und ließ sie auf einem
Viertel der Zeit leise wirken. Die erste Fassung nahm außerdem Pakete mit winzigen Werten für 16 Bit und meldete daraus einen Pegel von 0,13: ein ständiger Rumble von 80 bis 96
von 255. Laut Besitzer war die Vibration damit spürbar, aber nicht punktgenau.

Moonlight bekommt zwei Motorwerte, also bleibt es eine Annäherung an die Haptik eines DualSense. `HapticEnvelope` nimmt Spitzen statt
Mittelwerte und lässt nach 2 bis 4 Paketen los (40 bis 90 ms); der Anteil unter 120 Hz geht zum großen Motor, der Rest zum kleinen. Der
Pegel fällt einmal je Paket auf das 0,36-Fache und hält in den 10-ms-Ticks dazwischen. Kommen keine Pakete mehr, hält er drei Ticks und
fällt dann je Tick auf das 0,6-Fache. In einem Gefecht erreichten die Spitzen 0,77 und der tiefe Anteil 0,49. Mit Quadratwurzel und voller Motorstärke fand der Besitzer das viel zu stark, daher linear,
höchstens 128 von 255, und was länger als eine Viertelsekunde anhält, klingt aus.

`haptic_strength` (Prozent, Vorgabe 100, höchstens 200) skaliert die Vibration. Was keine ganze Zahl in diesem Bereich ist, gilt als 100,
und `sunshine.log` nennt den Schlüssel (`src/input/pad_settings.hpp`, wie `trigger_knock_strength`). Der Host prüft alle 2 s, ob sich
`sunshine.conf` geändert hat (ein Wächter in `poll_pad_output` für alle drei Schlüssel); das gilt also Sekunden nach dem Speichern, auch im
laufenden Stream, ohne Neustart von Host oder Konsole. Er vergleicht Schreibzeit und Größe. Die Konsole führt die Schreibzeit in ganzen
Sekunden, und FTP kürzt die Datei vor dem Schreiben: Mit der Zeit allein las der Host einmal in 17 Speicherungen die halb geschriebene Datei
und sah danach dieselbe Zeit. Mit der Größe fehlte auf 13.00 keine von 48 Speicherungen, darunter 8 absichtlich so getaktete.
Weiter unbemerkt bleiben zwei vollständige Speicherungen gleicher Größe in derselben Sekunde mit einem Blick dazwischen (3 von 3); die
zweite gilt dann erst mit der nächsten Änderung.

Der Kanal gehört der Konsole, nicht einem Pad. Deshalb bekommt nur das Pad des Hosts (`input.roles`) seinen Rumble, und der Host liest ihn
nur, solange dieses Pad da ist; ein zweiter Spieler spürt sonst die Schüsse des ersten.

Ein Spiel mit eigenem Rumble behält es: `MotorChoice` nimmt den Kanal erst, wenn die klassischen Motoren 5 s auf null standen. UFC 3 (PS4) setzt
die Motoren, Uncharted lässt sie auf null.

Beim Beenden schließt der Host den Kanal zuerst, und der Steuerport geht erst nach den Streams und ihrer Aufnahme zu, damit ein neuer Host nicht auf
die Sitzung des alten trifft. Einmal auf 9.60 im Stream mit offenem Kanal geprüft: Die Konsole blieb an, Kanal, Ton und Aufnahme schlossen mit
`rc=0` vor dem Start des neuen Hosts.
