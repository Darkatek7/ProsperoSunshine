# ProsperoSunshine Roadmap

Stand: 29. Dezember 2026, Release 1.0.0. Dieses Dokument sagt, was als Nächstes kommt. Was ausgeliefert ist, steht in
`CHANGELOG.md`, was live geprüft ist, in `STATUS.md` (Kurzfassung und „Offen und bekannte Grenzen“). Ziel und Regeln für das
PS5-Backend: `PLAN.md`. Bei Widersprüchen gilt für Fakten `STATUS.md`, für Reihenfolge und Abnahme dieses Dokument.

Die erledigten Pläne (Phasen 0 bis 9 mit den Paketen P0.1 bis P9.11 und den Spikes R1 bis R6, Release 0.1, Zielbild v1.0,
Meilensteine, der Plan für Tastatur und Maus als Controller, die Übersicht je Release) stehen unverändert in
[`docs/roadmap-archive.md`](docs/roadmap-archive.md). Verweise wie „ROADMAP P9.1“ in Code und Doku meinen die Pakete dort.

Eine Aufgabe ist erst erledigt, wenn ihr Nachweis in `STATUS.md` steht; auf der PS5 heißt das ein Live-Lauf mit Log, nicht
nur ein erfolgreicher Build.

## Von 0.9 bis 1.0

Die folgende Reihenfolge gilt für Releases. Der nummerierte Themenkatalog darunter bleibt als Referenz für
Messwege, Firmware-Unterschiede und ältere Verweise erhalten. Die Stabilitätsarbeiten nach 0.8.2 fließen direkt
in 0.9.0 ein.

| Etappe | Ziel | Nachweis vor Abschluss |
| --- | --- | --- |
| 0.9.0 | Überblick, Controller-Test, Tasten je Spiel, Sprachauswahl und Warnung bei Aufnahmeabbrüchen | Beide Builds und Apps, Tests einschließlich Weboberfläche, H.264 und HEVC auf der Konsole, Prüfung der gepackten CI-Dateien vor Veröffentlichung |
| 0.9.1 | TV-Standby, Fernzugriff und Payload Manager (#73, #81, #80, #84) | Vergleich TV an/aus mit HDMI am betroffenen Gerät, Firmware und Ausgabemodus festhalten. LAN, direkte Tailnet-Adresse und Subnet-Router mit gleichem Client und Codec vergleichen. [Messprotokoll](docs/stream-report.md) je Lauf auswerten. Katalog nach Veröffentlichung in Payload Manager laden und Prüfsumme abgleichen. |
| 0.9.2 | Eingabe (#72, #74, #77) | Astro Bot auf der Weltkarte mit echtem DualSense prüfen, L2/R2 und Boost vergleichen. Layoutwechsel während des Spiels und Zurückholen am lokalen Pad testen. Ein gesperrtes Profil bleibt gesperrt. |
| 0.9.3 | Einrichtung und Sprachen (#76) | Erstinstallation aus dem Store bis zum ersten Stream ohne Hilfe. Deutsche und chinesische Texte auf Mobilgerät prüfen lassen. Fehlende Texte und Konsolenhinweise ergänzen. |
| 0.9.4 | Stabilität und Leistung | Bildabstände und Aussetzer mit H.264 und HEVC messen, erneute Verbindungen prüfen, längere Sitzung mit Log auswerten. |
| 0.9.5 | Stabilität und Firmware 4.x | Leere Videolesungen, Wiederverbindungen, HDMI-Standby und 4.03 getrennt prüfen. |
| 0.9.6 | Audio und Controller | Quellpegel und Haptikzähler im Web prüfen. Getrennte Kanäle und Lautsprecher erst nach Messung zusagen. |
| 1.0 RC | Unterstützte Kombinationen festlegen | Zwei Spiele jeweils mindestens zwei Stunden mit Log, zehn Wiederverbindungen, ein zweiter Client, Upgrade mit erhaltenen Kopplungen und Rückkehr zur vorherigen Version. Ergebnis je Firmware und Client in der Matrix. |
| 1.0 | Freigabe | Keine offenen Abstürze, Datenverluste oder reproduzierbaren Blockaden in zugesagten Kombinationen. Release-Dateien aus der CI erneut auf der Konsole prüfen. Bekannte Grenzen in README und Release-Hinweisen benennen. |

Für 1.0 bleibt der Ruhemodus außerhalb der Zusage. 120 fps, Lautsprecher am Controller und weitere Firmware-Ports
sind eigene Untersuchungen. Native Haptik und Neigungssteuerung bleiben bis zum Test im Spiel je Client ausgewiesen.
Ein fehlender Test auf einer weiteren Firmware schränkt die Zusage ein.

## Abnahme von 1.0.0-rc.2

0.9.5 und 0.9.6 sind Entwicklungsschritte im Kandidaten. Der stabile Download bleibt 0.9.4.

- Firmware 13.00, Linux-Testclient im LAN. Normal und Debug mit beiden Codecs, Pakete zu 1024 und
  1392 Byte unter H.264 im Wechsel. Auf Pausen in Bild und Ton prüfen.
- HDMI-Standby mit angeschlossenem TV prüfen, CEC an und aus, 4K und 1080p. Über einen echten
  Tailnet-Pfad den [Vergleich](docs/stream-report.md) mit denselben Client-Einstellungen wiederholen.
- Firmware 4.03 durch den Mitwirkenden testen lassen. Angaben zu anderen 4.x-Versionen bleiben offen.
- Die zweistündige Spielsitzung gilt nach dem Bericht des Besitzers vom 25. Dezember 2026 als erledigt (`STATUS.md`). Vor 1.0
  stehen noch Upgrade und Rückkehr mit den finalen Paketen aus.
  Den gestoppten RC1-Lauf nicht als zweistündigen Nachweis zählen.

## Abnahme von 1.0.0-rc.1

Der erste Durchlauf betrifft Firmware 13.00 und den Linux-Testclient im LAN.
[Prüfbereich](docs/firmware-matrix.md#prüfbereich-für-100-rc1) und [Messungen](STATUS.md#100-rc1-auf-1300)
getrennt nach Build und Client festhalten. Für beide Spiele zählen jeweils mindestens 7200 Sekunden
zwischen erstem und letztem Bild. Pausen ab 100 ms auswerten, auch wenn keine Bildnummer fehlt.
Bei einem Abbruch den betroffenen Lauf nach der Korrektur vollständig wiederholen.
Vor Freigabe den Aussetzer beim achten Verbindungsaufbau mit H.264 und 1392 Byte nachprüfen.
Dazu erneute Verbindungen mit derselben Einstellung und mit 1024 Byte vergleichen.

## Stand nach den lokalen Tests bis 0.9.4

0.9.4 bündelt die Entwicklungsstände 0.9.2 und 0.9.3. Die Triggerwerte sind portabel geprüft.
Die [Tests auf 13.00](STATUS.md) decken zwei gleichzeitige Kopplungsanfragen auf der PS5, zehn erneute
Verbindungen und einen 150-Sekunden-Lauf ab. Die nächsten Praxistests sind der Vergleich am betroffenen
Fernseher und im Tailnet, die Trigger in Astro Bot sowie Einrichtung und Übergabe mit echten Geräten.
Die zwei langen Spielsitzungen für den Release Candidate bleiben offen.

## Themenkatalog

1. **Menüs je Profil (PR #38):** nach 0.5.0 auf `main`, mit dem Testclient und mit echtem Moonlight (6.2.0, Linux) auf 13.00
   geprüft (`STATUS.md`, „Konsolenmenüs, PR 38“ und „… mit echtem Moonlight“). Offen: Tastatur und Moonlight auf Windows,
   Android und iOS.
2. **Zweiter Aufnahmekanal** (seit 0.2.4) weiter prüfen. Auf 13.00 gemessen: gleicher Modus teilt Kanal 0, H.264 neben HEVC,
   1080p neben 720p und SDR neben HDR auf Kanal 1, das erste Gerät geht zuerst, ein drittes Gerät, die Übernahme in
   Kanal 1, 4K für Kanal 1 und 5 Minuten Kanal 1 allein (`docs/status-archive.md`, „Zweiter Aufnahmekanal im Host“). Offen:
   - echtes Moonlight auf mehreren Geräten;
   - 14.x: Der zweite Kanal ist dort aus (`ps_capture_second_channel_allowed`). Auf 14.10 bekam Profil 175 in 6 s keine
     Zuteilung, der laufende Stream verlor seine Aufnahme, und 180 blieb danach belegt (Issue 101, ein Fall). Auf 13.00 trat
     das in fünf Runden mit Vibration nicht auf. Wieder an, sobald ein Bericht zwei Kanäle auf 14.x zeigt.
   - 10.x: ob Profil 175 dort neben 180 aufgeht. Schlägt es fehl, tritt das Gerät wie in 0.2.3 bei oder wird abgewiesen.
   Eine eigene Bitrate je Gerät auf demselben Kanal geht nicht, beide Kanäle teilen bei gleichem Codec und gleicher
   Auflösung den Encoder (`docs/status-archive.md`, „HDR-Metadaten, Slices, 120 fps, zweiter Kanal“).
3. **120 fps:** auf 13.00 nicht machbar, laut Code auch nicht auf der Pro. libSceVenc hat Presets nur für 29,97 und 59,94 fps;
   Timing 2 heißt „Rate der Ausgabe“ und endet bei 120 Hz mit `0x80c70004`. Remote Play und Game Live Streaming nutzen nur
   30 und 60 (`docs/re/encoder-options.md`, Abschnitt 4). Die Gegenprobe mit Timing 2 bei 60-Hz-Ausgabe ist gemessen: Es
   öffnet, liefert aber nur 29,97 fps, weil der Scan-in dann jedes zweite Bild nimmt. Bei jeder neuen Firmware die
   Preset-Tabelle von libSceVenc auf 119,88 fps (`0x2ed4`) durchsuchen.
4. **Raumklang:** seit 0.3.1 hinter dem Schalter „Surround“, mit angenommener Reihenfolge (`docs/status-archive.md`, „Für
   0.3.1“). Offen ist, welcher der 12 Kanäle welcher Lautsprecher ist; das braucht eine Konsole, die 5.1 oder 7.1 ausgibt.
   Der Host loggt alle 30 s die Pegel der 12 Kanäle (`12-channel levels`); ein Bericht damit und mit dem, was aus welchem
   Lautsprecher kam, bestätigt oder korrigiert `src/audio/channel_map.hpp`.
5. **13.60 (Issue #1):** Der Host wartet seit 0.2.3 bis zu 6 s auf die Zuteilung und schreibt `RUNNING granted after N ms`,
   wenn es länger dauert. Ein Bericht damit zeigt, wie lang die Zuteilung dort braucht. Danach die Checkliste in
   `docs/firmware-porting.md` für 13.60.
6. **10.x:** 10.20 ist geprüft, 10.40 streamt HEVC laut Nutzerbericht (Issue #2). Offen: H.264 kommt dort in 34 Slices je
   Bild, und die Hardware-Decoder unter Windows nehmen höchstens 32 (weißes Bild). Seit 0.3.1 setzt der Host dort die
   Slice-Felder von Remote Play (`cfg+0x40/0x44/0x48`, Offsets aus SceRemotePlay von 13.00); 10.20 nimmt sie an und
   schneidet trotzdem 34 Slices. Ein Mitwirkender hat dafür einen Patch an FFmpeg und an moonlight-qt-deps geschickt
   (November 2026, Discord), damit Moonlight für Windows solche Bilder dekodiert. Sobald er in einem Moonlight-Release ist:
   H.264 auf 10.x mit Moonlight für Windows nachprüfen und README und `STATUS.md` anpassen. Das Feld, das auf 10.x die
   Slice-Zahl setzt, bleibt eine Alternative (eine Sonde, die freie Wörter im Encoder-Block durchprobiert, oder
   SceRemotePlay von 10.20). Bis dahin HEVC empfehlen.
   Größere Modi auf 10.x (Issue #39): Ein Titel mit 1080p-Ausgabe (`video out mode 0x44`, VLC, Black Myth: Wukong) beendet
   seit dem Fix einen laufenden 1440p/4K-Stream. Startet die Session selbst den Titel, sollte die erste Capture erst öffnen,
   wenn er die Ausgabe hat (`0x13c` → `0` → `0x44` nach 3,5–3,7 s; Zeitlimit für Titel, die `0x13c` behalten), dann
   beginnt der Stream gleich in 1080p. Außerdem die abgelehnte Ausgabe merken, damit der nächste Stream ohne den
   Umweg über den Arbitrator (bis 6,4 s) direkt 1080p öffnet. Skalieren auf die Stream-Größe bräuchte ein Feld im
   Capture-Record, das nicht bekannt ist.
7. **Ruhemodus: ausgeschlossen** (Entscheidung des Besitzers, 29. November 2026). Er ist nicht unterstützt und gehört nicht
   zur Zusage für 1.0; die README sagt das unter „Known limits“. Seit PR 78 (nach 0.8.2) beendet der Host seine Streams,
   bevor die Konsole schläft, und bleibt. Nach dem Aufwachen startet er seine Dienste neu, wo der Ruhemodus die Ports
   genommen hat (`wait_or_ports_lost`), aber erst, wenn die Konsole wieder arbeitet. Gemessen hat das nur der
   Mitwirkende auf 11.40 (STATUS, „Ruhemodus beendet die Streams, der Host bleibt“ und „Ruhemodus: Dienste erst nach dem
   Aufwachen neu“). Auf der Konsole hier gibt es vorerst keine Ruhemodus-Tests (Besitzer, 7. Dezember 2026: mit kstuff
   nicht stabil). Offen ist, warum `sunshine.log` dort nach sechs Zyklen 0 Byte hatte; der einmalige Hänger im ersten
   Test hier ist ungeklärt. Wecken aus Moonlight geht nicht (`docs/status-archive.md`, „Wecken aus Moonlight“, Issue
   #10).
8. **Längere Spielsitzung** in 4K mit HEVC in Moonlight: Am 3. November 2026 lief sie beim Besitzer länger ohne Probleme
   (Bericht, Logs nicht ausgewertet). Am 29. November 2026 sagt der Besitzer, dass mehrstündige Sitzungen inzwischen
   ohne Ausfall liefen; das ist sein Bericht, kein ausgewertetes Log, und steht darum nicht in `STATUS.md`.
9. **Weitere Clients (P9.6):** Steam Deck und Shield sind ungeprüft. Co-op mit echtem Moonlight auf mehreren Geräten ist von
   einem Tester belegt (vier Spieler auf 10.20, Issue #11), hier nur mit dem Testclient. Noch ungeprüft ist, wie Moonlight auf
   dem Handy die Meldung bei falschem Dynamikbereich zeigt.
10. **HDR** weiter prüfen:
    - andere Clients und Bildschirme, wegen der festen HDR10-Werte statt echter Metadaten;
    - ein Spiel, das sicher HDR ausgibt;
    - die Matrix aus `docs/re/hdr.md`, Schritt 5 (die Einstellung ändert der Nutzer);
    - ein Gerät ohne HDR, das einem HDR-Stream beitritt.
    Außerdem Touch und Bewegung in einem Titel, der sie nutzt.
11. **Seltene Fehlstarts:** 1 in 86 Starts im Docker-Client, 0 in 300 im Windows-Client, davon 150 mit 0.2.4
    (`docs/status-archive.md`). Ohne neuen Fehlstart gibt es hier nichts zu suchen; das Docker-Netz bleibt der
    wahrscheinlichste Grund.
12. **Adaptive Trigger (P9.10):** Moonlight für PC müsste die Effekte beim Beenden zurücksetzen
    (`docs/re/adaptive-triggers.md`).
13. **Gäste und Profile (Issue #15):** Seit 0.3.2 gehört die Host-Rolle einem gepairten Gerät statt dem ersten Slot
    (`src/input/pad_roles.hpp`, Patch 0016), und Gäste haben weder PS noch Create. Seit 0.5.0 legt die Webseite je Gerät die
    Konsolenprofile fest, als die es spielt, oder dass es nur zuschaut (PR #33). Offen, mit einer Probe auf der Konsole: ob der
    Host einen echten Controller an der Konsole erkennt, was ein Stream-Pad mit zwei DualSense an der Konsole macht, und ein
    echter Controller, der über die Benutzerauswahl der Konsole dazukommt. Danach, falls noch nötig, ein Schalter „Guests can
    only play“.
    - **Wer hält welches Profil (seit 0.7.0; gemessen ist, was in `STATUS.md` unter „Pads gehen mit ihrem
      Gerät“ steht, auf 10.20 und auf 13.00, alles Übrige hier nicht; offen ist dort, ob ohne Patch 0050 eine Taste auf der
      eigenen Tastatur eines Geräts über die Übernahme unten bleibt):** Die Pads eines Geräts gehen jetzt mit
      seiner letzten Sitzung, auch wenn ein anderes Gerät weiter streamt (Sunshine-Patches 0045 bis 0052: Ende von
      Sitzungen außerhalb der Slot-Sperre, Eingaben nur von der Sitzung, der die Eingabe gehört, und was die alte Sitzung
      hielt, wird bei der Übernahme losgelassen, ein Start auf dem Weg zur Sitzung hält die App und lässt nur seinen
      eigenen Halt los, `/cancel` entscheidet einmal, und ein Quit, das nur der Start eines anderen Geräts aufhielt, wirkt,
      wenn dieser Start ohne Stream endet; `src/control/session_end.hpp`, `session_run.hpp`,
      `src/input/input_transport.hpp`, `pad_release.hpp`); die Webseite hat den Reiter „Players“ und
      „Release controller“ (`SEATS`, `LINKS`, `RELEASEPADS`). Anlass war ein Vorfall auf der Konsole eines Mitwirkenden (PR 66): Ein Gerät mit freier
      Profilwahl streamte unbeaufsichtigt weiter, ein zweites verband sich und trennte sich wieder, danach nahm das Spiel
      den DualSense an der Konsole nicht an. Logs davon gibt es nicht. **Vermutungen, keine Befunde:**
      - *Ursache.* Entweder hielt das Pad des zweiten Geräts das Profil weiter (Sunshine behielt es bis zum Ende der letzten
        Sitzung), oder das Pad des noch laufenden ersten Streams hielt es, oder die Konsole hat den DualSense beim Anmelden
        eines Stream-Pads abgemeldet (`DEVICE_REMOVED`, `docs/status-archive.md`, „Mehrere Controller am selben Nutzer“).
        Welche davon es war, ist offen; dass eine App nur einen von zwei Controllern desselben Nutzers annimmt, ist dort mit
        einzelnen Titeln beobachtet, keine Regel der Konsole. Gemessen ist seither der erste Weg mit einem Titel
        (`STATUS.md`, „Pads gehen mit ihrem Gerät“): Solange ein Stream-Pad im Profil des Besitzers saß, nahm das Spiel vom
        DualSense nichts an, obwohl die Konsole ihn im selben Profil angemeldet hatte; sobald das Pad weg war, nahm es ihn
        an. Abgemeldet hat die Konsole den DualSense dabei nicht.
      - *Ein DualSense übernimmt ein Profil.* Was der Bus dann für das vom Host gesetzte Pad meldet (niemand, ein anderes
        Profil, Fehler), ist nicht gemessen. Bis dahin bleibt es dabei: höchstens fünf Rückbindungen bei einem anderen
        Profil, keine bei „niemand“ (nur Log und Anzeige), Abmelden 45 s nach dem letzten Pad, und ein Profil, das vorne
        angemeldet blieb, darf sein Gerät jederzeit wieder nehmen. Der Host sieht keine echten Controller; ob er damit
        einem Spieler am Fernseher das Profil nimmt oder ihn abmeldet, ist offen.
      - *Das Spiel nach dem neuen Pad.* Ein Gerät, das später zurückkommt, bekommt ein neues Pad im selben Profil. Ob ein
        Spiel dabei pausiert oder die Konsole wieder fragt (freie Profilwahl), ist nicht gemessen.
      - *Aus dem Review des Stands (gelesen, nicht gemessen, alle drei schon vor den Patches so):* (a) Läuft ein Start
        nach seinen 10 s ab, während sein RTSP-Handshake noch läuft (ein Client auf einer schlechten Leitung), beginnt die
        Sitzung trotzdem, die App ist dann aber schon als beendet markiert. Abhilfe wäre, den Start erst bei ANNOUNCE
        abzurechnen oder eine Verbindung, die ihn hält, mitzuzählen. (b) Ein zweiter Start, während einer wartet, wird
        still verworfen, obwohl `/launch` oder `/resume` schon mit 200 geantwortet hat; die RTSP-Verbindung des zweiten
        Geräts bekommt dann den Start des ersten (mit verschlüsseltem RTSP scheitert ihr Handshake). Zwei Geräte, die in
        derselben Sekunde starten, können das treffen. Abhilfe: die Anfrage mit 503 ablehnen, solange ein Start wartet.
        (c) Sunshine zählt eine gehaltene Taste einmal, für das Gerät, das sie zuerst drückte, auch über die eigenen
        Tastaturen der Geräte hinweg: Halten zwei Geräte dieselbe Taste, kommt sie hoch, sobald das erste loslässt oder
        seine Eingabe übergeben wird.
    - **Drei Messungen dazu, auf der Konsole** (von 1 und 2 ist gemessen, was ohne DualSense, ohne Spiel vorne und mit
      einem Gerät mit eigenen Profilen geht; der Rest steht aus):
      1. *Zurückgebliebenes Pad oder laufender Stream.* A mit freier Wahl streamt, B kommt dazu (einmal im selben Profil,
         einmal in einem anderen) und geht per Trennen, per Zeitüberschreitung und per Quit. Dazu `STREAMS`, `SEATS` und
         im Log `virtual pad N detached`; dann der DualSense im Spiel und im Home-Menü, und `DEVICE_REMOVED` im Klog.
         Reagiert er, sobald nur das Pad von B weg ist, war es das zurückgebliebene Pad; erst nach „Release controller“
         für A, genügt der vergessene Stream.
      2. *Wiederverbinden nach 10 s und „Release controller“ mit einem Gerät.* An- und Abmelden des Pads, Profil,
         Reaktion desselben Spiels, Zustand nach 45 s. Dasselbe mit einem zweiten Stream, und `RELEASEPADS` bei gehaltener
         Taste (das Pad darf erst nach dem Loslassen und einem neuen Druck zurückkommen).
      3. *Ein DualSense nimmt ein gesetztes Profil, dann eines in der Frist.* Zuerst: Was meldet der Bus, erscheint
         `seated back`? Dann Profil U am DualSense nehmen, während V vorne ist, 45 s warten: Wird U abgemeldet, und kann
         ein für U zugelassenes Gerät es zurücknehmen?
14. **Webseite (Issue #21):** seit 0.4.0 im Release, auf 13.00 gemessen (`STATUS.md`, „Webseite“). Offen:
    - die Seite im Browser am PC (am Handy angesehen, ohne Befund);
    - PIN-Eingabe, „End stream“ während eines Streams, Umbenennen und Entfernen über die Seite;
    - „Save and restart host“, 403 von einer Adresse außerhalb, die Seite nach echtem Ruhemodus.
    Später, falls gewünscht: Geräte sperren, die Host-Rolle je Gerät auf der Seite zeigen.
15. **Tastatur und Maus als Controller (P8.10):** seit 0.3.3 im Release. Auf `main`, noch in keinem Release und ohne
    Konsolenrunde: Die Webseite hat Standardprofil, „Keys by game“ und Mausgeschwindigkeit unter Settings, die App nur „Keys
    by game“ (ihre Seite hat keinen Platz mehr), und der Apps-Tab der Webseite gibt jedem installierten Spiel ein Profil
    (`KEYBOARD`/`SETKEYBOARD`, `src/input/profile_list_edit.hpp`, Sunshine-Patch 0043), gegen den Nachbau der Host-API
    geprüft. Offen: die Konsolenrunde dazu; eigene Profile und geänderte Tasten gibt es weiter nur in `keyboard_profiles.txt`
    (`docs/keyboard-profiles.md`). Ungeprüft in einem Spiel sind die Profile
    `driving`, `fighting`, `platformer` und `sports` und Firmware 13.00 (`docs/status-archive.md`, „Tastatur und Maus als
    Controller“).
16. **Große Dateien aufteilen:** `src/sunshine/platform_ps5.cpp` (jetzt `platform_ps5.cpp`, `audio_ps5.cpp`, `input_ps5.cpp`,
    `input_seats_ps5.cpp`, `input_pads_ps5.cpp`, `input_kbm_ps5.cpp`, `input_ps5_internal.hpp`) und `app/src/psapp/screen.cpp`
    (jetzt `screen.cpp`, `screen_sheets.cpp`, `screen_sheets_draw.cpp`, `screen_draw.cpp`, `screen_internal.hpp`) sind als
    reine Verschiebung aufgeteilt, Zeile für Zeile verglichen; seit 0.6.8, auf 13.00 aus dem Speicher geprüft
    (`STATUS.md`, „Stream-Verlauf“). `src/platform/ps5/capture.c` bleibt eine Datei: ein Zustandsautomat mit gemeinsamem Zustand, an dem die
    Tests direkt hängen. Beim Aufteilen aufgefallen und danach behoben, auf 13.00 aus dem Speicher geprüft (`STATUS.md`,
    „Verlust ohne Keyframe, Text im Hintergrund und echtes Moonlight“): `profiles_changed` setzte beim Wegnehmen eines Pads nicht
    alles zurück, was `free_gamepad` zurücksetzt (Motorwahl, Kombos, letzter Zustand, gehaltene PS-Taste der Tastatur; jetzt
    beide über `forget_pad_state`); und ein langer Text über `unicode` hielt die Eingaben und Rückmeldungen aller Pads auf,
    solange er lief (er wird jetzt im Hintergrund getippt, höchstens 512 Zeichen warten).
17. **Formatierung für neuen Code:** `.clang-format` (Host und Tests; die App hat ihre eigene in `app/`) und `.editorconfig`
    liegen im Repo, abgestimmt auf den bestehenden Stil: Mit clang-format 18 weichen rund 10 % der alten C++-Zeilen im Host und
    6 % in der App ab, deshalb nur über `git clang-format` für geänderte Zeilen, nie für ganze Dateien. Die C-Dateien sind
    ausgenommen. Offen: ob CI geänderte Zeilen prüfen soll.
18. **Verlauf der letzten Streams auf der Webseite** (Wunsch aus Issue 63): seit 0.6.8, auf
    13.00 aus dem Speicher geprüft (`STATUS.md`, „Stream-Verlauf“). Die letzten 20 beendeten Streams mit Gerät, Modus, Dauer,
    gesendeter Rate, Round-Trip und wie oft das Gerät ein neues Bild verlangt hat; die Liste überdauert einen Neustart des
    Hosts (`src/control/stream_history.hpp`). Die angemeldete Ansicht ist am PC in Chrome geprüft, gegen einen Nachbau der
    Host-API mit `HISTORY`-Zeilen aus der Konsolenrunde (Desktop- und Handybreite, hell und dunkel, ohne Skriptfehler und
    ohne Überlauf). Offen: dieselbe Ansicht vom Host selbst und ob die App den Verlauf auch zeigen soll. Eine Zahl
    verlorener Bilder gibt es nur mit `reference_frame_invalidation` (Punkt 22): Ohne nennt Moonlight dem Host keine.
19. **Haptik als Rumble** (seit 0.6.7-beta.3, Issue 30, PR 35, `haptic_mode = rumble`): auf 13.00 mit dem Testclient in Teardown
    und Astro's Playroom gemessen, von einem Mitwirkenden auf 9.60 (`STATUS.md`, „Haptik als Rumble und Trigger-Knock“), mit
    Moonlight für Linux an einem virtuellen Pad („Verlust ohne Keyframe, Text im Hintergrund und echtes Moonlight“). Offen:
    echtes Moonlight mit einem DualSense und andere Firmware. Der Kanal gilt für die ganze Konsole, darum bekommt nur das Pad
    des Hosts das Rumble.
20. **IPv6** (Issue 64, `address_family = both`, seit 0.6.7 für IPv4 und IPv6): im Heimnetz über die link-lokale Adresse
    gemessen, auch mit Moonlight für Linux (dessen Kommandozeile die Adresse nur aus seiner eigenen Konfiguration nimmt).
    Ein Nutzer meldet einen Stream von außen über eine globale Adresse (Issue 64: Firmware 12.20, HEVC 1080p60, 0.6.10);
    seine PS5 nimmt also eine an. Hier nicht messbar, weil die Testkonsole keine weitere IPv6-Adresse annimmt. Bleibt
    experimentell (Entscheidung des Besitzers, 29. November 2026): keine eigenen Messungen geplant, Berichte von Nutzern
    kommen in die README.
21. **Fehlerkorrektur über das Internet** (`internet_fec_percentage`, seit 0.6.7): mit künstlichem Verlust gemessen
    (`STATUS.md`, „Fehlerkorrektur bei Verlust“). Offen: Berichte von echten Wegen (Mobilfunk, Tailscale), andere Bitraten,
    und ob 40 % dort den kleineren Bildanteil wert sind. Davon hängt ab, ob der Wert ab Werk leer bleibt. Eigene Messungen
    auf echten Wegen sind nicht geplant (29. November 2026); bis Berichte kommen, bleibt der Wert ab Werk leer.
22. **Verlust ohne Keyframe** (`reference_frame_invalidation` in `sunshine.conf`, ab Werk aus; seit 0.6.8): Bei HEVC nennt der
    Client die verlorenen Bilder, und der Encoder macht mit einem P-Bild weiter, das an einem Bild vor dem Verlust hängt,
    statt mit einem IDR (`docs/re/encoder-options.md`, Abschnitt 5; `src/video/loss_recovery.hpp`). Auf 13.00 mit dem
    Testclient und Moonlight für Linux gemessen: bei 6 % Paketverlust 4 bis 5 IDRs je 30 s statt 17 bis 21, längste Lücke 67
    bis 69 ms statt 97 bis 104 ms (`STATUS.md`, „Verlust ohne Keyframe, Text im Hintergrund und echtes Moonlight“). Offen, und
    der Grund für „aus“: die Hardware-Decoder der Geräte (Windows, Android, iOS, Fernseher), 4K, andere Firmware, ein Weg mit
    langer Laufzeit. Danach: ob der Schalter in App und Webseite gehört und ob er ab Werk an sein kann. Bleibt experimentell
    und ab Werk aus (29. November 2026): Die Geräte dafür fehlen hier.
23. **Ein Stream, dessen `/launch` die Mario-64-Demo startet** (Konsolenrunde p73, 0.6.9 genauso, 4 von 4 Versuchen): Die erste
    Öffnung der Aufnahme fällt in den Moduswechsel `0x138 → 0 → 0x140`, gibt nach 25 Wiederholungen (etwa 2 s) mit
    `0x81950008` auf, und die Sitzung endet mit `PS5 capture failed to start: -1`. Etwa 1 s später ist `0x140` da. p36 bekam für
    denselben Start `0x144` nach 6 Wiederholungen; ob „120-Hz-Ausgabe: Automatisch“ der Demo jetzt einen anderen Modus gibt,
    ist ungeprüft. Die Wiederholungen bleiben mit Absicht unter den 2 s, die der Client auf den Stream wartet
    (`capture.c`, `OpenVideo`). Die 2 s waren die Frist des Hosts selbst (`ping_timeout`), nicht die des Clients: Moonlight
    wartet 10 s auf das erste Videopaket (`FIRST_FRAME_TIMEOUT_SEC` in moonlight-common-c). **Umgesetzt, auf der Konsole
    noch nicht gemessen:** Die erste Öffnung eines neuen Streams wartet bis zu 5 s auf den Modus der Ausgabe, innerhalb
    von 8 s für die ganze Öffnung; eine Wiederöffnung, der Selbsttest und die Firmware-Probe behalten ihre Sekunde
    (`first_open_until` in `capture.c`, `tests/capture_open_test.c`). **Konsolenrunde p76 (13.00, am Limit des
    Testlaufs nach diesem Punkt abgebrochen):** Die 3 s ohne Modus kamen an diesem Abend nicht wieder, auch 0.6.10
    startete 2 von 2 Versuchen; die Lücke war 20 bis 40 ms, das längere Warten wurde also nicht gebraucht und ist damit
    nicht belegt. Dafür scheiterte einer von sechs Starts des neuen Stands anders: Modus da, `OpenVideo` einmal
    abgelehnt und 40 ms später angenommen, dann `Start rc=0x81950008` (Ressource nicht aktiv), 0,55 s nach
    `Started PPSA99310`, und der Stream endete am Start. **Dazu umgesetzt und gemessen** (`STATUS.md`, „… und der Start
    eines Spiels“): Ein neuer Stream versucht die ganze Öffnung nach genau dieser Ablehnung erneut, bis zu achtmal im
    Abstand von 250 ms und nur, solange vom Budget noch 1,5 s bleiben; gezählt wird sie gegen keinen Schalter. 24 von 24
    Starts lieferten Bild, 10 davon nach je einem neuen Versuch. Eine Wiederöffnung behält ihre Schleife. Die Ablehnung ist älter als PR 66: 0.6.10
    lehnte im Wechsel mit dem neuen Stand 4 von 12 Starts ab, jeder ein Stream ohne Bild. Vermutung aus derselben Runde:
    Sie trifft Öffnungen etwa 0,5 s nach dem Start des Spiels (die Hälfte abgelehnt), spätere ab 0,75 s nie; ein kurzes
    Warten nach einem eben gestarteten Titel könnte den ersten Versuch sparen, gemessen ist das nicht. Offen: dieselbe
    Ablehnung in der Wiederöffnung eines laufenden Streams zählt weiter gegen Schalter und
    Rate (nur die bei `OpenVideo` ist dort ausgenommen). Aus dem Review, gelesen: Beendet der Client den
    Stream in dieser Wartezeit, wartet das Ende der Sitzung sie ab (bis zu 5 s statt 1 s), und eine Wiederöffnung des
    anderen Aufnahmeplatzes wartet so lange hinter ihr; beides trifft nur, während ein gestartetes Spiel die Ausgabe
    übernimmt.
24. **Haptik als Wellenform** (Issue 72, `haptic_mode = native`, Sunshine-Patch 0054, `src/input/haptic_pcm.hpp`): Der Host
    schickt den Haptik-Kanal einem Client mit Vibepollos Wellenform-Erweiterung als Meldung `0x5601` (5 ms 48 kHz 16 Bit
    Stereo, unzuverlässig auf ENet-Kanal 8), wenn die Sitzung Merkmal `0x04` und der Controller Fähigkeit `0x8000` nennt;
    die anderen bekommen weiter Rumble (`docs/re/haptics.md`, „Wellenform zum Client“). Seit 0.8.2; auf 13.00 mit dem
    Testclient gemessen (STATUS, „Haptik als DualSense-Wellenform“), mit einem echten Client noch nicht. Offen: Nightjar unter Android und auf dem Mac mit einem DualSense am USB-Kabel in Teardown
    und Astro's Playroom, die Verzögerung gegenüber Rumble, und ob die Uhr des Kanals (64 Frames je 21,3 ms) gegen die des
    Hosts so wenig driftet wie angenommen. Der Controller-Lautsprecher (Issue 68) ist
    geprüft und geht so nicht: Eine normale PS5 gibt seinen Ton nicht heraus (`docs/re/haptics.md`, „Controller-Lautsprecher“).
    Nach 1.0.0-rc.4 ist `native` die Vorgabe.
25. **Übernahme von einem Controller an der Konsole** (Issue 77, `take_over_at_console`, seit 0.8.2): auf 13.00 gemessen
    (STATUS, „Profil von einem Controller an der Konsole übernehmen“). Offen auf der Konsole: das Zurückholen am DualSense
    nach einer Übernahme, ein Gerät, das nicht als das Profil spielen darf, und 10.20. Issue 71, Fall B (den Controller an
    ein Gerät weitergeben, das **nicht** als dieses Profil spielen darf), kann auf `ps_mbus_disconnect` und der Prüfung
    danach (`input/take_over.hpp`) aufbauen.
26. **Neigungssteuerung** (Issue 72, seit 0.8.2): Die Ausrichtung kommt an (STATUS, „Ausrichtung des Pads aus Moonlights
    Bewegung“); offen ist, ob ein Spiel mit Neigungssteuerung die Richtung so erwartet (Quaternion oder sein Kehrwert,
    Vorzeichen der Achsen), und `scePadResetOrientation`. Braucht ein solches Spiel oder einen Test eines Meldenden.
27. **Chinesisch, vereinfacht** (Issue 76, mehrere Nutzer, überall gewünscht): für eine der nächsten Versionen
    (Besitzer, 10. Dezember 2026). Reihenfolge:
    - die Webseite, die der Sprache des Browsers folgt (in 0.9.0 umgesetzt, Gegenlesen offen);
    - die Hinweise der Konsole im Stream (Systemschrift);
    - zuletzt die App, die eine chinesische Schrift im Paket braucht (Größe prüfen).

    Die Webtexte sind vorübersetzt. Die Rückmeldung der Melder steht noch aus.
28. **Haptik und Controller-Lautsprecher über AudioOut2** (Issue 94, GTA 6): erst prüfen, vorerst nichts im Host (Besitzer,
    22. Dezember 2026). Der Prototyp des Melders ändert den laufenden Spielprozess; das kommt nicht in den Host. Gesucht ist ein
    Weg ohne Eingriff ins Spiel (`docs/re/haptics.md`, „AudioOut2-Ports“). Reihenfolge:
    - Vergleich vom Melder: da (23. Dezember 2026, 12.20). Unser Pad meldet sich den Ports wie kein Controller, ein echter DualSense
      als Ausgabe; der Haptik-Kanal des Hosts trägt die Samples, sobald das Spiel welche liefert. Es liegt also am virtuellen Pad;
    - eine eigene Testanwendung, die selbst Ports vom Typ 3 und 6 öffnet, ihren Zustand mit beiden Controllern liest und einen Ton
      hineinschreibt, während der Host `ReadHaptic` liest. Dabei wird kein Spiel berührt;
    - den Lautsprecher kann diese Anwendung nicht mitlesen, `sceAvcap2OpenPadSpk` ist gesperrt (Punkt 24);
    - erst danach entscheiden, ob sich am virtuellen Pad etwas ändern lässt.
29. **Kernel-Zugriffe des Hosts nacheinander** (Issue 97): eingebaut, läuft auf 13.00 (`STATUS.md`). Das SDK liest und schreibt
    den Kernel über eine einzige Pipe ohne Sperre; `patches/sdk/0001-kernel-serialize-copies.patch` legt eine um `kernel_copyin`
    und `kernel_copyout`, für alle Payloads. Dass der Fehler Issue 97 oder den Neustart aus Issue 104 (14.42) verursacht hat, ist
    nicht belegt.
30. **Töne der App abschaltbar** (Issue 103): ein Schalter in den Einstellungen der App, nach 1.0.
31. **4K auf 4.x** (Issue 100): Die Sonde eines Nutzers auf 4.03 nahm am 29. Dezember 2026 bei Ausgabe 2160p echtes
    3840x2160 in H.264 mit 60 fps auf (`docs/firmware-4.md`). Der Schalter „1440p and 4K“ wirkt dort jetzt (aus ohne Zutun),
    1440p bleibt 1080p. Ein Nutzer streamte so 4K60 auf 4.03 (437 s, kein fehlendes Bild); kommt mit der nächsten Version.
32. **Tastatur und Maus neben einem Controller an der Konsole** (Issue 102): Mit `keyboard_mouse_pad = 0` nimmt die Konsole
    nichts von ihnen an, solange beim Verbinden schon ein Controller am selben Profil hängt; kommt er erst danach, gehen beide
    (Nutzerbericht, 14.42). Das ist die Regel in `padless_kbm_joins`: Sie gilt für Controller, bei einer reinen Tastatur
    und Maus kann sie wohl entfallen. Dazu der Schalter `keyboard_mouse_pad` in App und Web-Seite. Nach 1.0.
33. **Controller-Tabelle auf älterer Firmware** (Issue 106, 75): Auf 4.03 und 7.00 passt der Code des Aufrufs nicht zu dem
    geprüften, Profilkarten sagen dort immer „Spectator only“ und „Take over“ wirkt nicht. Der Hinweis nennt jetzt die Abhilfe. Für
    eine Unterstützung braucht es den Code des Aufrufs von dort: eine Sonde, die ihn nur liest.

## Bisherige Kriterien für 1.0

Aus den Meilensteinen (`docs/roadmap-archive.md`, „Meilensteine“) gilt weiter das Ziel für 1.0: eine klare Zusage, was
unterstützt ist. Fertig, wenn es eine Liste geprüfter Firmwares und Clients gibt, eine mehrstündige Sitzung in mindestens zwei
Spielen ohne Ausfall gelaufen ist, der Ruhemodus belegt oder klar ausgeschlossen ist und jemand ohne Vorwissen den Host nach
Anleitung aus dem Store neu installiert hat.

Stand der vier Punkte am 29. November 2026:

- **Liste geprüfter Firmwares und Clients:** steht (README „What is verified“, mit den Nachweisen in
  `docs/firmware-matrix.md`). Sie trennt, was hier gemessen ist, was ein Mitwirkender gemessen hat und was Nutzer melden.
  Ohne Bericht sind 14.20, 14.22 und 14.40, Steam Deck, Shield und Apple TV.
- **Mehrstündige Sitzung:** erfüllt nach dem Bericht des Besitzers (Punkt 8).
- **Ruhemodus:** ausgeschlossen (Punkt 7).
- **Neuinstallation ohne Vorwissen:** erfüllt nach dem Bericht des Besitzers: Mehrere Nutzer haben den Host ohne Hilfe aus
  dem Store installiert und gestreamt.

Die zwei Dinge davor sind auf 13.00 gemessen (`STATUS.md`, 30. November 2026) und mit 0.7.0 veröffentlicht: die Pads,
die mit ihrem Gerät gehen (Punkt 13, PR 66), und der Stream, dessen `/launch` ein Spiel startet (Punkt 23). Nicht Teil der Zusage und weiter experimentell: IPv6, die Fehlerkorrektur über das Internet und
der Verlust ohne Keyframe (Punkte 20 bis 22).

Erledigt seit 0.1.0: 60 fps, Moonlight-Discovery per mDNS, HEVC, HDR, 1440p und 4K, Modi unter 1080p, Rumble, Lichtleiste
und adaptive Trigger, mehrere Spieler und ein eigener Modus je Gerät über den zweiten Aufnahmekanal, Tastatur und Maus, die
Haptik von PS5-Spielen als Rumble (eine Annäherung, ab Werk aus) und ein abschwächbarer Trigger-Knock.

Weiter offen: weitere Firmware-Versionen (Checkliste `docs/firmware-porting.md`; ResourceArbitrator per NID, Rest live zu
prüfen).

Bewusst nicht geplant: harte Trigger nach dem Stream lassen sich nur in Moonlight beheben. AV1, Mikrofon und Internetzugriff durch den Host selbst
(Moonlight über das Internet geht mit der eigenen Portfreigabe oder Tailscale).

## Risiken

| Risiko | Wirkung | Gegenmaßnahme |
| --- | --- | --- |
| Encoder-Last über 50 Mbit/s | Am Testclient mit Rauschbild bis rund 151 Mbit/s sauber, in einem Spiel oder mit echtem Moonlight nicht gemessen | Klemme auf 150 Mbit/s nur auf 13.00, sonst 50; das Nutzer-Setting von Moonlight entscheidet, wie viel ein Client anfragt |
| Firmware-Update ändert Offsets oder Strukturen | Capture fällt aus | ResourceArbitrator per NID mit Tabellenabgleich, Ablehnung bei Fehlschlag; Avcap2-Datensatz und Pad je Version live prüfen (`docs/firmware-porting.md`, `firmware_probe.elf`) |
| Avcap2 im Spiel verweigert | Manche Titel bekommen kein 1440p oder 4K | Rückfall auf 1080p im selben Stream, Meldung statt Absturz |
| Upstream-Drift bei Sunshine | Aufwändige Updates | Fester Commit, kleine dokumentierte Patches, Updates nur gezielt |
