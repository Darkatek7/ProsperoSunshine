# Changelog

## Unreleased

### Added

- A stream that asks for 1440p or 4K while the console's output is too small for it now says so on the screen when it starts, and
  what helps without a 4K screen: starting the console with the HDMI cable unplugged ([issue
  98](https://github.com/Darkatek7/ProsperoSunshine/issues/98)). It stays quiet when a game holds the output at 120 Hz.
- 4K with H.264 on firmware 4.x, behind the experimental switch "1440p and 4K", which had no effect there
  ([issue 100](https://github.com/Darkatek7/ProsperoSunshine/issues/100)). A user streams 3840x2160 at 60 fps on 4.03 with it, over
  seven minutes without a missing frame. That firmware has no 1440p mode, so a device that asks for 1440p gets 1080p.

### Changed

- Where the host can't read which controllers are at the console (seen on firmware 4.03 and 7.00), a stream kept out of its profile
  now hears what helps: turn off the controller at the console and start the plain "PS5 Screen". The Take over setting
  says that it doesn't work there ([issue 106](https://github.com/Darkatek7/ProsperoSunshine/issues/106)).

### Fixed

- Two threads of the host can no longer disturb each other's kernel accesses. The SDK copies to and from the kernel in several steps
  over one shared pipe, without a lock, so an access that overlapped with another could reach a wrong address. No report is
  traced to this yet; it is a possible cause of a console that restarts or hangs.

## 1.0.0 (2026-12-29)

The first stable release since 0.9.4. The sections of the release candidates below list what else came with it. Supported here
are firmware 13.00 and 10.20; other versions rest on reports from users and contributors (README, "What is verified"). Rest mode
is not part of the promise.

### Fixed

- Streams on firmware 14.00 ([issue 98](https://github.com/Darkatek7/ProsperoSunshine/issues/98)): the console refused the
  capture settings the host used there (13.00's). It now uses those of 13.60. Users stream on 14.00, on a PS5
  and a PS5 Pro, with a test build that has these settings, and the firmware probe there accepts no others. 14.10 gets them
  too: a user's log shows a day of streams with them. If 14.10 refuses them, the same stream tries the earlier ones.

### Changed

- On firmware 14.x a second device no longer gets a capture channel of its own ([issue 101](https://github.com/Darkatek7/ProsperoSunshine/issues/101)).
  On 14.10 the second channel once ended the running stream, and no stream started afterwards. A second device now joins the
  running stream with its codec, dynamic range and resolution. Moonlight picks a codec that fits by itself unless one is
  forced; a device that asks for another dynamic range is told to change its HDR setting.
  Firmware below 14.00 keeps the second channel; on 13.00 it works, also with vibration on.
- The firmware probe also keeps a sample of its 2160p modes when samples are asked for, so that a run shows whether the
  picture really is 4K ([issue 100](https://github.com/Darkatek7/ProsperoSunshine/issues/100)).

## 1.0.0-rc.5 (2026-12-26, pre-release)

### Changed

- **Vibration is on unless you turn it off**, as with a controller at the console: without `haptic_mode` in `sunshine.conf`
  it is now **Native** instead of off. A client that plays DualSense haptics gets the game's waveform, every other client
  rumble. This also applies after an update if you never set it. To turn it off: Settings → Controller → **Vibration** →
  Off in the app or on the web page (`haptic_mode = off`). An Off or Rumble you chose before stays.

### Fixed

- A host that once didn't find one of the console's capture calls no longer refuses every stream until it restarts ([issue
  97](https://github.com/Darkatek7/ProsperoSunshine/issues/97), 12.20). It looks a missing call up again right away, and a
  stream that still fails on it leaves the next one free to try anew. Firmware 13.00 and 10.20 weren't affected.
- The host and the other payloads start on firmware 14.40 and 14.42 too: the SDK's start-up code they are built with now
  knows these versions. Older hosts end there without a message. No report from either version yet.

## 1.0.0-rc.4 (2026-12-24, pre-release)

### Added

- A blocked haptic channel (`haptic_blocked`) can be cleared without a file manager ([issue
  91](https://github.com/Darkatek7/ProsperoSunshine/issues/91)): in the app under Settings → Vibration and in the web page's
  overview. Both say why vibration is gone; the app's diagnostic report names the reason too. On the control socket it is
  `HAPTICS [CLEAR]`.

### Fixed

- Vibration from the haptic channel comes back after the console took the capture away ([issue
  92](https://github.com/Darkatek7/ProsperoSunshine/issues/92)). When the channel didn't open during such a loss, the host
  gave up on it for the rest of the stream. It now tries again after 1, 2, 4 and 8 s, and starts anew once the capture has
  reopened.
- A host that stopped shortly after such a loss, with the haptic channel already closed, no longer leaves `haptic_blocked`
  behind, which kept the channel closed from then on (part of [issue
  91](https://github.com/Darkatek7/ProsperoSunshine/issues/91)).
- The host and the other payloads start on firmware 14.20, 14.22 and 14.23 ([issue
  95](https://github.com/Darkatek7/ProsperoSunshine/issues/95)). The SDK's start-up code they were built with didn't know
  these versions and ended them without a message. On 14.23 a user streamed H.264, HEVC and HDR up to 4K60 with a test
  build; 14.20 and 14.22 have no report yet.
- After rest mode the host starts its services again only once the console works again, where its power state can be read,
  and their files are there ([PR 96](https://github.com/Darkatek7/ProsperoSunshine/pull/96), by a contributor).
  Rest mode takes the ports while the console is still on its way there, and a start right then found no files: on 11.40
  with 0.9.4 it ended the host and cost it its pairings in one of two sleeps.
- A controller joins again after every rest mode, not only the first one in a host's life. Right after waking, the host
  signed out a profile that rest mode had signed out already. After that failed call it no longer noticed the next
  sign-out, so it didn't sign the profile in again and couldn't seat the controller (`0x809b0081`).

### Documentation

- README names PS5 Remote, a separate ESP32 project that turns on a console that is fully off ([issue
  93](https://github.com/Darkatek7/ProsperoSunshine/issues/93)).

## 1.0.0-rc.3 (2026-12-17, pre-release)

### Added

- The host's identity, pairings and settings can live on the M.2 SSD or a USB drive, which may survive a console reset
  ([issue 89](https://github.com/Darkatek7/ProsperoSunshine/issues/89)). Use the app's Settings → Data location to move
  them there or back. The host copies the files, reads each one back and compares it, then switches. You can also take
  over a drive's folder after a reset. The one-line file `/data/prosperosunshine/data_location` points the host and the
  app at the folder; the logs, the host ELF and the console's own markers stay on the console. If the drive isn't there
  at start, the host waits, warns and offers only the control socket. It doesn't start with a new identity. README,
  "Data on an M.2 or USB drive".

### Fixed

- The app starts on firmware 13.42: it asks for 512 MiB of flexible memory instead of 1 GiB, which 13.42 refused with
  CE-105773-3 before the app ran ([issue 87](https://github.com/Darkatek7/ProsperoSunshine/issues/87)).
- Paired devices could get lost when `sunshine_state.json` couldn't be read for a moment at start ([issue
  88](https://github.com/Darkatek7/ProsperoSunshine/issues/88)): the host moved the valid file aside as if it were broken
  and started over with a new identity. It now tells a missing file, a failed open or read (logged with the error) and
  content that isn't JSON apart, and reads again for close to two seconds before deciding. A file it can't read stays
  where it is and nothing is saved over it until the next start. Only content that isn't JSON is moved aside, to the first
  free `.corrupt`, `.corrupt.1`, ... name, so an earlier backup is never replaced. When the file is missing, the log names
  a backup that still holds the host's identity and how to take it back (README, Troubleshooting).

### Changed

- The virtual controller's short insert request (firmware 4.x) is tried only on 4.x. On 13.00 and 10.20 a failed first
  insert no longer sends it.
- When a virtual controller reaches no one, the log says whether its profile is still signed in and whether anyone is in front.

### Documentation

- Firmware 4.03 was tested with 1.0.0-rc.2 by a contributor ([issue 75](https://github.com/Darkatek7/ProsperoSunshine/issues/75)):
  ten H.264 1080p60 streams with sound and controller without a missing frame, four capture losses each reopened in
  about 0.4 s, the 150 Mbit/s and below-1080p switches work, 1440p and 4K requests end as 1080p60. The firmware probe ran fully;
  the validator refuses one more record word (0x170), and the refused set varies between runs (`docs/firmware-4.md`).
- Firmware 13.42 is listed as a user report: host 0.9.4 streams H.264 at 1080p60, the app didn't start with 1 GiB of flexible memory (issue 87, fixed above).
- README, Pairing: how to pair and set the web login without the app, over the control socket, with a PowerShell variant.

## 1.0.0-rc.2 (2026-12-15, pre-release)

### 0.9.5 stability and compatibility work

- Try reopening a capture after three seconds of consecutive empty reads. Stop after three unsuccessful
  recoveries without a frame. A stream with frames arriving at the host keeps its capture.
- Integrate the experimental firmware 4.x path from [PR #85](https://github.com/Darkatek7/ProsperoSunshine/pull/85)
  (issue 75). The contributor tested H.264 at 1080p60, audio and controller input on 4.03.
  4.00 to 4.51 take a 0x230-byte capture record of their own (offsets from PBS-Payload's 4.03 profile, GPL-3.0), and 4.03's
  libScePad hands the controller state over through a 16-byte request: the host tries the 24-byte one first and the short
  one when that is refused, so 13.00 and 10.20 send what they always did. On 4.x HEVC, HDR and 1440p/4K are not offered (no
  ReadVideo2, no such mode: those switches say "No effect here" and a client that asks gets 1080p), the 150 Mbit/s and
  below-1080p switches stay, and the firmware probe knows the record. One console, 4.03, one client; the limits and the
  round still to run are in [docs/firmware-4.md](docs/firmware-4.md). Thanks to the contributor of PR 85.
- Report audio pauses, failed error correction and presentation time across the largest video arrival gap.

### 0.9.6 audio and controller work

- Show live source levels and the requested audio layout on the dashboard.
- Separate captured haptic activity from native blocks accepted for transmission and send failures.
  The controller speaker and discrete surround remain open investigations.

## 1.0.0-rc.1 (local tests)

- Stream reports now retain the candidate version, including the debug suffix.
- The [two-hour stream check](tools/moonlight/README.md#two-hour-stream-check) compares received and decoded frames, elapsed video time and audio packet counts.

## 0.9.4 (2026-12-12)

This release includes the 0.9.2 and 0.9.3 development milestones.

### Streaming

- Pace a delayed batch of small video packets over the remaining frame budget where possible.
- Discard stale bitrate readings on reconnect and preserve the sample window across frequent dashboard polls.
- Warn when outgoing video stays at zero. A new [timing tool](tools/moonlight/README.md#frame-arrival-checks) measures client frame intervals and gaps.

### Pairing and setup

- First-device setup now has a host address shortcut and a direct link to PIN entry.
- Select a waiting device by name and address. The four-digit PIN stays with that request when the list changes.
- Localized pairing errors and dates in the language selected on the web page.

### Controllers

- Per-game trigger calibration, optional resistance suppression and adaptive effects that follow L2/R2 swaps. [Setup](docs/controller-remap.md).
- Trigger knock changes now update a running effect. Reset peaks in the controller test without closing it.

## 0.9.1 (2026-12-12)

- **Recent streams** now shows capture interruptions and peak sampled ping per stream. Download a text report
  with optional TV, PS5 output, network path and Moonlight readings. Older records keep unknown values blank.
- **Players** labels Moonlight's packet size. It cannot tell whether a stream used LAN, Tailscale or a subnet router.
- **PS5 Payload Manager** custom source for stable releases, with a versioned standalone host and SHA-256 (issue 84).

## 0.9.0 (2026-12-12)

### Added

- **Live overview.** The web page shows each stream's mode, outgoing bitrate, round trip and recent link readings.
  A new host shows how to pair its first device. The diagnostic report is one click away.
- **Test controller** shows the last input sent to each virtual pad, including stick positions, digital buttons
  and both trigger values. Hold a trigger to see its peak. Samples are kept in memory and the game still receives input.
- **Button swaps per game** (issue 74). Put the title ID and pairs such as `cross=circle` in
  `button_remap.txt`. [Format and limits](docs/controller-remap.md).
- **German and Simplified Chinese on the web page** (issue 76). The browser chooses by default. Change the
  language in the header. Untranslated text stays in English.
- **Repeated capture loss warning** (issues 73 and 81). Three losses on one channel within ten seconds
  trigger a hint in the log and overview. Try the suggested HDMI checks if this occurs with the TV in standby.

### Changed

- **Streams end before the console goes to rest mode, and the host stays.** The host watches the system's power state
  flags, as the contributor of PR 78 found them, and ends every stream while the console still runs it: their
  controllers leave the console and the capture session closes. After waking it goes on, and where rest mode took its
  ports it starts its services again, as before. A stream running into rest mode had left the host unreachable after
  waking, and froze a console on 11.40 in one of three tries by that contributor, who also measured the change there: six
  sleeps in one host process, two with a 4K stream running, and a new stream after each wake. `end_streams_on_rest = 0`
  in `sunshine.conf` lets streams run into rest mode as before.

## 0.8.2 (2026-12-07)

### Added

- **Haptics as the DualSense waveform** (PR 79): **Vibration** set to **Native** under Controller in the app's Settings
  (`haptic_mode = native`) sends PS5 games' haptic channel itself to a client that plays DualSense haptics with
  Vibepollo's waveform extension (message `0x5601`): Nightjar, Delos and Nonary's Moonlight fork. The console's 3 kHz
  channel goes out at the extension's 48 kHz. As with Rumble, only the client driving the host's controller gets it; a
  client that doesn't play the waveform, or whose control connection lacks encryption or the extension's channel, gets
  rumble. On 13.00 the waveform reached our test client in full, about 184 blocks a second; we haven't felt it with a real
  client. Thanks to the contributor of PR 79, who uses it daily with Delos and Nightjar.
- **Controller orientation** (issue 72): the host estimates the virtual DualSense's orientation from Moonlight's
  accelerometer and gyro readings, so a game that reads how the controller is tilted gets it. On 13.00 a title read the
  orientation as the host wrote it; tilt controls in a game are still untested, and heading can drift.
- **Taking a profile over from a controller at the console** (issue 77, off by default): with **Take over** on under
  Controller in the app's or the web page's Settings (`take_over_at_console = 1`, read within seconds), a stream that only watches because a
  controller at the console plays as its profile takes that profile with **Up+Triangle** held for 2 seconds, on a profile
  its device may play as. The host puts the stream's controller on it and turns the controller at the console off; a
  controller that doesn't turn off (the test tools' virtual one) makes the host take the stream's controller off again
  a few seconds later, and the device may try again after 20 seconds. Turning the DualSense on and picking the profile
  at the console takes it back as before. The call that turns a controller off was measured on 13.00 with a DualSense
  and with the tools' virtual controller. On 13.00 the take-over turned a DualSense off and the stream played on, and
  with the tools' virtual controller the host took the stream's controller off again after five seconds.

### Changed

- **Keys by game** is set on the web page now, beside the keyboard's other two settings and its choice per game: the
  app's Settings page had no room left, and its tile went to **Take over**.

### Fixed

- A request for the controller while a controller at the console held the game got "There is no controller to pass"
  when the host had no controller of its own on the console: whether a game is in front was only looked at while it had
  one. Found on 13.00 with the test tools' controller at the console.

## 0.8.1 (2026-12-05)

### Fixed

- **A controller at the console can take its profile over from a stream.** Turning a DualSense on while a stream's
  controller played as its profile, and picking that profile at the console's "Who's using this controller?", left the
  stream's controller in it: the game went on reading only that one, also while a friend drove it, and the DualSense did
  nothing. The host now takes its controller off within about two seconds, ends a friend's turn with it, and the stream
  only watches while the controller at the console plays as the profile; a profile the host signed in for the stream is
  that player's from then on. Tried on 13.00 with a DualSense, with and without a friend's turn (`STATUS.md`).

## 0.8.0 (2026-12-05)

Tried on a PS5 Pro with 10.20 (`STATUS.md`) by the contributor of PR 70, before the change below for devices that can
choose freely or aren't set yet: with Moonlight for Windows (its keyboard as the controller) and a DualSense at the
console in a game, a stream started from the card of the profile in use only watches while the DualSense keeps playing;
one started from a free profile's card plays as it without the console's question, also when left and entered again.
With test clients: two devices that can choose freely, where the second finds the first one's profile marked in use,
only watches from its card and plays from another one's beside it; a device with two profiles of its own (its two cards
and the games, the plain "PS5 Screen" refused by its ID, playing from its second card over a game, a second controller,
switching); a spectator; Quit from a card with a game open; the own keyboard and mouse of a device that can choose
freely; and, with the bind delayed on purpose, a controller bound late going off again before the question shows. On a
PS5 with 13.00 (`STATUS.md`), with test clients and Moonlight 6.2.0 for Linux: the cards beside the games and the plain
"PS5 Screen", no question for any stream's controller, the console's controller list with the test tools' controller
standing in for a DualSense and once with a real DualSense, and passing the controller between three devices.

### Added

- **Passing the controller between devices** (issue 71, the idea and its design by a contributor): a device whose stream
  only watches holds Up+Triangle for 2 s to ask for the controller the game reads; its player holds Up+Square for 3 s to
  accept or taps Down+Square to decline, and taps Up+Square to take it back at any time. The friend's input then drives
  the player's own controller on the console, in the player's profile, and rumble and trigger effects go to the friend;
  nothing on the console changes. One request at a time, 90 s to answer, one request per device per 90 s. The friend
  never gets PS or Create, can't switch profiles, and waits while no game is in front. The Players tab shows the request
  with Accept and Decline, and the passed controller with Take back; `SEATS` has a `pass` line, and the control socket a
  `PASS` command. Not yet when the game's controller is one at the console (a DualSense in the room), nor while one at
  the console plays as the player's profile beside the stream's controller (the game may read either). The friend's own
  keyboard and mouse don't act as the player's profile meanwhile. Tried on 13.00 with three test clients over the Mario 64
  demo (`STATUS.md`); not with a controller at the console, nor with a client's keyboard as the friend.

### Changed

- **A profile switch says "<old> switched to <new>"**, no longer "passed the controller to", which now means passing it
  to another device.
- **The profile is picked in Moonlight, and the console no longer asks "Who's using this controller?".** Whoever answered
  that question from a stream could pick the profile someone in the room was playing as, and the console then took it
  from them: their controller was disconnected, and once it was back the game still answered only the stream's, until
  that stream ended (seen on 10.20 with a game in front). No device gets the question now. Moonlight's list has a "PS5
  Screen" per profile the device may play as, with the profile's picture and name, and a stream started from one plays
  as that profile, seated by the host as a device with its own profiles always was. A profile in use, by a controller
  in the room or by another device, carries a red **Spectator only** badge, and a stream started from it only watches:
  the console says so, and the player leaves it and picks another. A name the card's font can't draw (Japanese, Chinese,
  Korean) is left off the picture, and Moonlight shows it in the app's name (on hover in Moonlight for PC). Thanks to the contributor of PR 70.
  - **Only these profiles:** a card per ticked profile, in place of the one "PS5 Screen", next to the games. The host
    refuses the one without a profile for such a device, also by an ID a client kept, unless none of its profiles is on
    the console any more. Further controllers, and a game started from the list, join as the next ticked profile that is
    free, as before, and switching profile works as before.
  - **Can choose freely**, and a device not set yet: the games and the plain "PS5 Screen" stay as in 0.7.0, with a card
    per profile of the console on top, so such a device sees every profile's name and picture, and which are in use. From
    a game or the plain "PS5 Screen", the host's device's first controller plays as the console's user, as before: the
    one profile signed in, or the console's first while none is (the host signs it in). While more than one is signed
    in, the console asked; now that controller only watches, and its player picks a card. A profile the host signed in
    for a device that just left stays that device's until the host signs it out again (45 seconds after it left, or
    later while a game started for it is still open), so that it can come back to it: it isn't anyone else's console's
    user meanwhile, and its card says **Spectator only** to the others. From a card, it plays as that profile.
  - A profile the host left signed in because it was in front (issue 52) belongs to no device: any device that may play
    as it joins it, from its card too, as 0.7.0's lists did.
  - A device that reconnects within a few seconds keeps its controller in the profile it plays as, also when a second
    profile was signed in meanwhile or the console didn't answer; it only leaves it when the new stream was started for
    another one. A further controller of such a device, and one of another such device while the console's user
    is taken, only watch, and the console tells the player to pick a card or to have the device given its profiles. A
    Quick Play guest, which needed the question, can't be added for now.
  - A card's Quit closes no game (`close_game_on_quit`), also when it comes after the card's stream ended.
- **A profile is in use while a controller at the console is on it, and free while none is, also when someone signed it
  in there.** The host reads the console's list of controllers and their profiles, as the contributor of PR 70 found it
  with a probe (`src/probes/pad_profile_census/`), and leaves its own stream controllers out. A profile signed in at the
  console without a controller on it carried **Spectator only** for every card and every device's list: its card plays
  now, the host doesn't sign it in and never signs it out, so one person with one profile can stream it from away. One
  with a controller at the console on it (a DualSense, the test tools' pad) is **Spectator only**, and a stream's
  controller that would play as it only watches: from its card, from a device's list, and as the console's user from a
  game or the plain "PS5 Screen", where the host bound it beside that controller before. The console names the profile,
  and a press joins once that controller is off, without restarting the stream; a device's keyboard and mouse wait the
  same way, and once on the console stay for the stream unless another device's controller joins that profile. Where
  the list can't be read or is full, or another kind of device the console lists is on a profile, everything goes as
  before for it. `sunshine.log` and the diagnostic report say
  `controller_table=ready`, `unsupported`, `retrying` or `down` at the host's start, a controller's log line how long
  reading the list took, and `SEATS` gives each profile's `controllers=`; the web page's Players tab shows a controller
  at the console. Read on 13.00 with a virtual controller standing in for a DualSense, and by the contributor on 10.20 on a PS5
  Pro with DualSense controllers. Thanks to the contributor of PR 70 for the probe.
- **Moonlight shows a running app only on the device that streams it**, and a game left running after its stream
  (`close_game_on_quit`) only on the device that started it. Every other device sees nothing running, and picking the
  game another device streams, or "PS5 Screen", joins that stream, as Resume did. With every device seeing what ran,
  Moonlight asked to quit it before it started a profile's "PS5 Screen", and on Yes it showed "The running game wasn't
  started by this PC" and started nothing; and a device trusted with every app closed a game another device had left
  running, with that device's unsaved progress. What changes against 0.7.0:
  - A second player clicks the game, or "PS5 Screen", instead of Resume; on iOS and Android a plain tap, where the
    menu had "Resume App" or "Resume Session".
  - A device trusted with every app no longer quits another device's left game from its list, which no longer shows it.
    A trusted device that joined the game still closes it when it quits as the last one streaming.
  - The device that started a game doesn't see it running while another device streams it: picking it joins, and its
    Quit no longer ends in Moonlight's "wasn't started by this PC" error. Once the game is left running again, it shows
    there with Resume and Quit as before.
  - Picking another game while one runs is refused with a message that names the running one and says to pick it to
    join, in place of "An app is already running on this host".
  - serverinfo over HTTPS says FREE to a paired device without a stream of its own while another device streams; over
    plain HTTP it still tells everybody what runs.
  - A device's keyboard and mouse are its own for every device now, in the profile its first controller plays as: the
    console's shared ones belong to no profile, and the console asks who uses them too. Without a controller (with
    `keyboard_mouse_pad = 0`), they sit where its first controller would, and go when its stream ends.
  - `sunshine.log` and the diagnostic report say at the host's start whether the system library that seats controllers
    in profiles is up. Without it, a device not set yet still plays as the console's user while one profile is signed
    in, as before; every other controller waits.
- **Choosing "Can choose freely" on the web page asks whether you trust the device**, and saving it marks the device
  Trusted. A no goes back to **Only these profiles** with what was ticked. The profiles to tick show only under **Only
  these profiles**.

### Fixed

- **The console could ask "Who's using this controller?" for a controller the host was seating in a profile**, most of
  all for the first one after the host started, also in 0.7.0 for a device with profiles of its own. The host binds a new
  controller to its profile right after adding it, and the login manager asks about one it finds without a profile a
  few milliseconds later. The first bind also loaded the system library for it, which took 5 ms (10.20): the question
  came up, and whoever answered it could pick any profile and was signed in as it. The library is loaded when the host
  starts now. And as the host can't see whether the console asks, a controller whose bind answers later than 2 ms after
  its add is taken off again at once and added anew, once; late twice, it stays off until the next press. That is in
  time: the question only comes up 60 to 95 ms after the add, never did for a controller gone after 8 ms, and one that
  was up went 10 to 20 ms after its controller (`pad_race_probe`, 10.20). The same for a device's own keyboard and mouse,
  which stay off for a second when late twice. The host's controller of a device not set yet is seated this way too:
  before, the console only gave it the profile without asking while exactly one was signed in.
- **The host opened the console's focus flag into a 4-byte value, and the console writes an 8-byte handle there**
  (when a stream starts a game). In 0.7.0's builds padding followed it, so nothing showed; in a test build of this
  release it zeroed the controller list's state, and the list counted as unreadable.

## 0.7.0 (2026-11-30)

Tried on a PS5 Pro with 10.20 and on a PS5 with 13.00, with test clients on "PS5 Screen" and a demo title
(`STATUS.md`): a device leaving while another streams, **Release controller**, a reconnect right after leaving, Quit
beside another stream, a key held across a reconnect, Quit beside a launch that never comes, a stream that starts a
game, what the Players tab is fed, and a controller at the console next to a stream's in the same profile, with a game
in front. Not tried yet: the console's question for a device that can choose its profile freely, a console that refuses
to remove a controller, removing a device with a launch on its way.

### Added

- **Players on the web page:** a new tab shows who plays as which console profile right now. For each profile: whether
  it is signed in and in front, and which stream's controller plays as it, how long that controller has been idle, or
  that only the console has it. For each stream: whether it seems to come over the internet or from home, its mode,
  whether it plays or only watches and why, its round trip now and a small graph of the last five minutes with the
  requests for a new picture. Spectators are listed with their resolution. A controller that may use PS and Create says
  so (**PS menu**), and the top of the tab names what is on the PS5's screen: the game, or the home screen and the
  system's menus. **Release controller** takes a device's
  controller off the console while its stream goes on (it comes back at the next new button press), for a stream nobody
  plays on whose controller keeps a profile. The host can't see controllers at the console, so a profile without a
  stream's controller shows as signed in at the console, no more. On the control socket: `SEATS`, `LINKS` and
  `RELEASEPADS <uuid>`. Thanks to the contributor of PR 66, who also found and fixed the controllers that stayed (under
  "Fixed").
- The web page shows the app's icon, on the sign-in page too (a 96 px copy the browser may keep for an hour). Thanks to
  the contributor of PR 65.
- **What is verified** in the README: which firmware versions and which Moonlight clients have run, and by what kind
  of evidence (measured here, measured by a contributor, a user's report). `docs/firmware-matrix.md` has the details.

### Changed

- **Rest mode is not supported**, and the README says so. The host still starts its services anew when it finds its
  ports gone after a wake, but a console that rests with a stream or a game open can come back with a host that needs a
  restart, and that is not tested any further. End the stream before the console rests.
- IPv6, forward error correction for streams over the internet and reference frame invalidation stay experimental.

### Fixed

- **A stream that started a game could end at its start.** While a game comes up, the console's video output changes
  its mode and the capture service may refuse the host for a moment. A new stream had one try: with 0.6.9 and 0.6.10 a
  stream whose launch started a game failed four times of four in one session (the output had no mode for about 3 s),
  and in a later session, where the mode was back within 40 ms, 0.6.10 lost four such streams of twelve because the
  service refused the capture's start half a second after the game's. A new stream now waits up to 5 s for the output's
  mode, and its open is tried again when the start is refused that way, inside the 10 s Moonlight gives the first
  picture. Measured on 13.00: 24 launches of 24 streamed, ten of them after one such retry. The long gap without a mode
  did not come back in those sessions, so the longer wait for it has only its unit tests behind it.
- **A device that had left kept its controller on the console while another device streamed.** While one device
  streamed, a second device that connected and then only disconnected (Moonlight closed, the network gone) left its
  virtual controller on the console until the first device's stream ended as well: Sunshine keeps a client's controllers
  for a reconnect, and the host only removed them with the last stream. That controller kept its console profile, so
  the profile was never signed out and counted as taken for other devices. And while a stream's controller plays as a
  profile, a game may take nothing from a controller at the console that joins the same profile: measured with one
  game, which answered that controller again as soon as the stream's controller was gone. Whether that is what happened
  in the session this started from isn't known (the stream that kept running may have held the profile just as well). A
  device's
  controllers now leave the console when its last session ends, whoever else streams (Sunshine patch 0045). A device
  that comes back later gets its controller added anew; whether a game pauses for that isn't measured. A stream that is still running keeps its controller as before; the Players tab shows it, with
  how long it has been idle.
- **A device's controller could take a profile away from another stream's controller.** A profile the host had signed
  in counted as free once no controller the host itself had seated played as it, also while the controller of a device
  that can choose freely played as it because the console had given it that profile. The next controller of a device
  limited to that profile then took it over. Such a profile now counts as taken.
- A controller the host seated in a profile and the console then gave to nobody (the profile taken over by another
  controller, or signed out on the console) kept counting as playing without a word: its input reached no one. The log
  now says so, and the Players tab shows it. The host doesn't take the profile back.
- A device's own keyboard and mouse stayed on the console when its last controller left while it still had a second
  controller it never used.
- A profile the host couldn't sign out was logged as signed out and forgotten. It is now tried again.
- **Reconnecting at the wrong moment could take a new stream's controllers away.** Three races between a session that
  ends and one that starts, all in how Sunshine keeps a client's input for a reconnect (Sunshine patches 0045 and 0046):
  - The last running session ended while a new one was being set up: the host marked the app stopped and removed every
    kept controller, the new session's with them. What ends with a session now goes by the sessions the host still has
    a place for, and one being set up has its place.
  - Quit from one device while another streams, **End stream** and removing a device removed that device's sessions
    first and its controllers a moment later: a session of the same device starting in between lost its controllers.
  - A device that reconnected while its old session was still ending had the buttons and keys it was holding let go
    when the old session finished. An ending session now leaves its input alone once a later session of the same device
    has taken it over. What the old session itself held (a key, a mouse button, the keyboard's controller, the
    gamepads) is let go once as the new one takes over, where that device pressed it, also on its own keyboard and
    mouse, and only what that device pressed: another device's keys stay down (Sunshine patches 0047 and 0050).
  Ending sessions also no longer waits for them while holding the lock a starting session needs.
- **More of the same, around a reconnect and around Quit** (Sunshine patches 0047 to 0052):
  - What a device's old session had queued or timed still acted on its new one: a press passed on late, a held Select
    turning into PS, a key repeating. And after a device's controllers were removed, packets still waiting could put
    one back for a moment. An input now takes only the packets and timers of the session it belongs to.
  - Shift, Ctrl or Alt held when a stream ended or was taken over by a reconnect stayed counted as held: the next
    stream's capitals could lose their Shift, and with all three held every key was tried as a shortcut until each was
    pressed again.
  - A left mouse button released in a stream's last hundredth of a second (a touch screen or an absolute mouse) stayed
    down on the console, and that device's next stream lost its right-button drag.
  - A game resumed or started in the moment the last stream ended was streamed while the host had already marked it
    stopped: nothing to resume later, nothing shown as running. A launch on its way to a stream now keeps it.
  - Quit from one device while another device's stream was just being admitted could close that stream, or the game
    under it. Quit now decides once, on what is there after the quitting device's own streams are gone. If all that
    kept the game was another device's launch and that device never comes, the Quit acts once its launch times out: the
    stream app ends and, with **Quit closes game** on, the game closes as the Quit alone would have closed it (Sunshine
    patch 0051). The Quit is forgotten once that device's stream is on its way, also when that stream then fails to start:
    the game stays open then, as after any stream that only ends. Such a late Quit doesn't put the display settings
    back.
  - A stream that was ended in the instant it came up could be miscounted, after which the host no longer noticed the
    last stream ending.
- **A device you removed could still start one more stream.** A launch it had been granted just before, waiting for its
  Moonlight or in the middle of connecting, went through. Removing a device now refuses those.
- A controller whose profile switch failed, and whose way back to its own profile failed too, was gone for the rest of
  the stream: no press brought it back. It now waits like a released controller, and a press after letting go adds it
  again.
- **Release controller says what happened.** If the console doesn't remove a controller, it stays as it was and the page
  says so instead of showing it as released; asking again tries again. With a button, trigger or stick still held, the
  controller comes back only after letting go and pressing anew: a held Select doesn't bring it back when Sunshine
  turns it into PS. If adding it back fails for a moment, the next press tries again, also after the page showed the
  controller as watching in between.

## 0.6.10 (2026-11-28)

### Added

- **Keyboard and mouse profiles without editing files.** The web page's Apps tab has a new card, **Keyboard and mouse**:
  every installed game shows the profile it gets and where that comes from, and takes any profile, your own ones from
  `keyboard_profiles.txt` too. A choice counts within a few seconds of the next key or mouse input, also for the game in
  front. The web page's Settings have **Keyboard profile**, **Keys by game** and **Mouse speed** under Controller; the
  app has **Keys by game** (its page has no room for more). The host writes a choice into `keyboard_profiles.txt` and
  leaves the rest of the file as it was.
- **The debug app can be sent through the host on any console:** with an empty `/data/prosperosunshine/app_through_host`
  it reads and writes its files through the running host, to test that way where it isn't needed (README, "Debug
  build"). The normal app ignores the file.

### Fixed

- **The host could crash on its way out.** Now and then (1 stop in 12 in a test round) it crashed after `host shutting
  down`, in every version so far: the HTTP server on port 47989 was closed from one thread while it took the next
  connection on another. `host_restart` connects to that port every 100 ms until it is closed, and a Moonlight that
  lists the console asks it now and then. The process was ending anyway and the next host started normally, but the
  console kept a crash report and the rest of the stop (the mDNS goodbye) was skipped. Now the stop and the accept take
  turns, on all of the host's servers: 47984, 47989, RTSP and the web page.
- **An `Error` line in the log that was none.** At the start of a stream, `sunshine.log` now and then got one or two
  `Error: RTSP: handle_read_plaintext(): Couldn't read from tcp socket: End of file` lines. They came from the host's own
  check of its ports every 5 seconds, not from a client, and nothing was wrong. The host no longer logs that as an error.
- **The app couldn't save settings on some consoles** ("Cannot use /data/prosperosunshine: missing", reported from 13.40
  with the Payload Manager). The app went by whether it could see `/data/homebrew`, and there it saw that but not the
  host's folder. Now it tries the folder itself, and where it can't use it, it reaches its files through the running host,
  the way built for 9.60. The message also says what `mkdir` answered, and Diagnostics shows what the app sees of
  `/data`.

## 0.6.9 (2026-11-26)

### Fixed

- **Games on the M.2 SSD were missing from the app list.** A game installed on the M.2 SSD has its folder there and none
  on the internal storage, the only place the host looked. So it was missing in Moonlight, in the web page's Apps list and
  in `keyboard_profiles.txt`. The host now also reads the app folder of the M.2 SSD and that of USB extended storage (the
  latter by the PS4's layout, not tried on a console yet).

## 0.6.8 (2026-11-26)

### Added

- **Recent streams on the web page** (issue 63). The first tab lists the last 20 streams that ended: the device, when it
  ended and how long it ran, the codec and mode, the bitrate asked for and the video sent on average, the round trip,
  whether the device came over the internet, and how often it asked for a new picture, which it does when it lost part of
  one (Moonlight doesn't tell the host which frames it lost).
  The host keeps the list in `stream_history.txt`, so it outlasts a restart; `HISTORY` on the control socket gives it, and
  `sunshine.log` gets a `Stream ended:` line per stream with the same numbers, without the device.
- **Going on after a lost frame without a keyframe** (experimental, off by default, HEVC only):
  `reference_frame_invalidation = 1` in `sunshine.conf`. A device whose decoder can do it then names the frames it lost,
  and the encoder goes on with an ordinary frame built on a picture the device still has, as long as no more than 7 are
  missing in a row; otherwise, and for H.264, a keyframe comes as before. Measured on 13.00 with 6 % of the packets
  dropped: 4 to 5 keyframes in 30 s instead of 17 to 21, the longest gap 67 to 69 ms instead of 97 to 104 ms. Several
  devices on one stream don't pay for each other's losses. With it on, Recent streams also counts the frames a device
  lost. Tried with the test client and Moonlight for Linux with software decoding only: hardware decoders are why it
  is off.

### Fixed

- **L1 and R1 in the app's number editor** took a hundred steps whatever the range, which threw Error correction, Rumble
  level and Trigger knock from one end to the other. The larger steps now fit the range: 1, 5 and 20 for error
  correction, 5, 10 and 50 for the rumble level; a port still moves by 1, 10 and 100.
- **A long text from a device's on-screen keyboard held everyone's input.** The host types such a text key by key,
  60 ms each, and did so on the thread that passes on every device's input: a pasted line of 100 characters stopped
  every controller for 6 s, and a button pressed just before it stayed down that long. The text is now typed in the
  background. A text that was the first thing a device typed also lost its first characters while the console took
  in the new keyboard; it now waits a second before the first key. No more than 512 characters wait to be typed; what
  comes on top is dropped and logged.
- **A controller taken out of a profile kept some of its state.** When a device loses the profile one of its controllers
  plays as (web page, Devices), that controller leaves and waits for a press. It kept its last buttons, a held PS from
  Windows+Esc and its motor choice for the controller that joins next; these are now forgotten as when a controller is
  unplugged.

## 0.6.7 (2026-11-25)

The release of the three betas below. New since 0.6.7-beta.3:

### Added

- **Controller settings in the app and on the web page.** A new group, Controller, holds what was `sunshine.conf` only:
  **Vibration** (`haptic_mode`, Off or Rumble), **Rumble level** (`haptic_strength`, 0 to 200 %) and **Trigger knock**
  (`trigger_knock_strength`, 0 to 100 %). The host reads these three within seconds while it runs, so Save is enough;
  Save's texts say so.
- **Error correction for devices over the internet** (`internet_fec_percentage`, 0 to 80, unset by default). The share
  of extra packets that rebuild lost ones was one number for every device, 20 %, taken out of the bitrate the picture
  gets. A device over the internet (one that asks for Moonlight's small packets, as for the pacing of 0.6.5) can now
  have its own; unset, it gets the value at home as before. The app and the web page show both in a new group, Error
  correction, as **At home** and **Internet**, and the log names the share at each such stream's start. Measured on 13.00
  with H.264 at 10 Mbit/s, moving content and packets dropped at random, three passes each: at 3, 5 and 10 % loss a
  stream lost 36, 246 and 937 of about 1800 frames with a share of 10 %, 8, 40 and 359 with 20 %, and 0, 4 and 32 with
  40 %, while the picture got 5.3, 4.8 and 3.8 Mbit/s. Loss in runs of 8 packets is helped less: at 10 % loss, 847, 688
  and 572 frames. So 20 % stays the default, and 40 is worth trying on a path that loses packets (README, "Playing over
  the internet").

### Fixed

- **`address_family = both` made the host IPv6 only** (issue 64). With that line in `sunshine.conf`, Moonlight over IPv4
  no longer reached the host, on the LAN either: FreeBSD, and so the PS5, keeps an IPv6 socket to IPv6 unless told
  otherwise, and Sunshine never told it (measured on 13.00 with 0.6.7-beta.3: the ports refused IPv4 and answered
  IPv6). The sockets now take both. A second fault behind it ended every session at its start with `ENet couldn't open
  UDP port 47999` on a console whose only IPv6 address is link-local; the control socket's address no longer goes
  through a lookup. Measured on 13.00 inside the home network: with `both`, H.264 and HEVC over IPv4 without a missing
  frame, and H.264 over the console's link-local IPv6 address likewise. A stream over IPv6 from outside is not tested;
  the test console has no global IPv6 address (README, "Over IPv6").

### Changed

- The app's setting **Quit closes the game** is now **Quit closes game**, and **Error correction (%)** is **At home**
  under Error correction, so that the first row of the Settings page fits the new group. The `sunshine.conf` keys are
  the same.

## 0.6.7-beta.3 (2026-11-23, pre-release)

### Added

- **Trigger knock** (issue 30, PR 34 by IlushaKAI): `trigger_knock_strength` in `sunshine.conf` (0 to 100, 100 unless set)
  turns down trigger effect `0x26`, the knock Uncharted sends at full strength when firing. A client writes it to a
  DualSense as it is, a hard knock. The strength of each zone is scaled and rounded, and 0 turns the knock off. The host
  picks up a change within seconds, in a running stream too. Measured on 13.00 with Astro's Playroom.
- **Vibration of PS5 games, as rumble** (experimental, off by default; issue 30, PR 35 by IlushaKAI): PS5 games send their
  vibration through a haptic channel and leave the classic motors alone, so clients got nothing. `haptic_mode = rumble` in
  `sunshine.conf` reads that channel during a stream and passes its level on as the two motor values, a rough match for a
  DualSense on the console. `haptic_strength` (0 to 200, 100 unless set) sets the strength. A game with rumble of its own
  keeps it. The channel is one for the whole console, so only the host's controller gets this rumble. Measured on 9.60 and
  13.00 (Teardown and Astro's Playroom vibrate). If the host stops while the channel is open, or a call into it faults, it
  leaves `haptic_blocked` in `/data/prosperosunshine/` and keeps the channel closed until that file is deleted.
- `trigger_knock_strength` and `haptic_strength` count only as a whole number in their range. Anything else, such as `off`
  or `70%`, counts as 100, and `sunshine.log` names the key; before, a typo read as 0 and turned the effect off.

### Changed

- **Stopping the host** (from PR 35 by IlushaKAI): the control socket now closes after the streams and their capture
  session, so "Restart host" and `host_restart.elf` don't start a new host while the old one still holds capture. This holds
  with `haptic_mode` off too. `host_restart.elf` and the firmware probe wait up to 20 s for it and then 2 s more.
- **The debug build logs how evenly the capture delivers frames** (issue 61). After each open of the capture and every 5
  minutes, `sunshine.log` gets two lines at log level `debug` (the debug build's default) about the next 300 frames: the
  smallest, average and largest gap between their reads and between the timestamps handed on, how many timestamps fell
  back to the read time, how each word of the frame descriptor steps, and the descriptor's words. On a firmware the host
  wasn't measured on, this shows where the encoder's clock and the capture stamp are. `docs/avcap2-descriptor.md` explains
  the lines.

## 0.6.7-beta.2 (2026-11-22, pre-release)

### Added

- **A 1440p or 4K stream can go on at 1080p when a game switches the console to 120 Hz**, for devices you choose.
  At 120 Hz a standard PS5 captures no 1440p or 4K, and the host ended such a stream. With **Follow the output's size**
  turned on for a device on the web page (Devices), its stream goes on at 1920x1080 instead, at the bitrate scaled down
  as for a stream that starts at 1080p, with a fresh keyframe carrying the new size first. The setting counts per device:
  when devices share a picture (a second player joined the stream), the ones that follow go on at 1080p and the ones that
  don't end, as before. At the next title switch whose output takes the old size again (the 120 Hz game closed), the
  host goes back to it for a stream whose devices all follow and all asked for that size: it reopens the capture once
  more at the old size and bitrate, which costs a second short gap in the picture. If the console still refuses it, the
  stream stays at 1080p until the next title switch. A stream that starts while such a game is in front starts at 1080p
  and goes up the same way when the game closes. Off by default, because some clients can't follow a size change
  mid-stream (Moonlight for Windows with D3D11 showed a broken picture, issue 39); `follow_output_size = 1` in
  `sunshine.conf` makes it the default for devices without their own setting. The control socket has `FOLLOWSIZE` and
  `SETFOLLOWSIZE`, and `sunshine.log` says "the console's output no longer takes 3840x2160 (120 Hz), going on at
  1920x1080 for the devices that follow the output's size" and, on the way back, "the console's output takes 3840x2160
  again (video out mode 0x13c), reopening at it for the devices that follow the output's size".

### Changed

- **Moonlight says which title is open when the host doesn't start a game.** While another title is open on the console,
  the host doesn't start the game a client picks, because that would close the other one and could lose its progress.
  Moonlight showed only "Failed to start the specified application"; now it shows, for example, "RetroArch is open on the
  console, and starting ProsperoStore would close it. Close it first, or pick PS5 Screen to go on with it." A title hidden
  from the device isn't named.

### Fixed

- **A device that joined another's 1440p or 4K stream is no longer switched to 1080p mid-stream** when the console's
  output stops taking that size and the first device's stream ends because of it. The joined device took the capture
  over and opened it like a new stream, which falls back to 1080p, so its picture changed size under a client that may
  not handle that (issue 39). It now reopens the capture at the size its client shows, with the same few seconds of
  patience as any reopen, and its stream ends too, unless it follows the output's size: then it goes on at 1080p.
- **A game starting or closing no longer ends a running 1440p or 4K stream at once** (issue 62). When the console takes
  the capture away, the host reopens it at the stream's size. If `OpenVideo` refused that size (`0x81950008`) while the
  output's mode stayed the same, the stream ended after about 200 ms. Within 3 s of the loss such a refusal now keeps the
  size for the next reopen, as a refusal while the output has no mode already did. A refusal that lasts longer still ends
  the stream, and the client's next stream falls back to 1080p. If a title really refuses the mode, the picture stays
  still about 3 s longer before the stream ends. Not when the output's mode says it can't hold the size: a game that
  sets the output to 120 Hz (RetroArch, seen on 13.00) leaves a standard PS5 no 1440p or 4K capture, so the stream ends
  at once as before, a new stream falls back to 1080p at the first refusal instead of trying a lower rate or another
  variant first, and `sunshine.log` names 120 Hz as the reason where the host read the output's mode (always for a new
  stream's fallback). With the console's 120 Hz Output set to Off, such titles keep 4K.
- **A game starting or closing no longer lowers a running stream's bitrate or trips an experimental switch** (issue 62)
  while the output has no mode or within 3 s of the loss. Such a failed reopen counted against the switches: a 4K stream
  at 63 Mbit/s went on at 50 Mbit/s, and a switch still on trial could step its variant or turn off. A new stream counts
  such a failure as before, so a title started together with it still gets a second open at the stream's size.
- **The app shows Start at boot as unknown when it can't tell** (issue 62). Where the Payload Manager keeps
  `autoload.txt` readable only by root, only a running host can read it; with the host stopped the home screen showed
  "Manual start". Now it says "Boot start unknown" and the line under the switch says to start the host. A host that
  comes up is asked at once. Diagnostics says whether the host starts at boot (on, off or unknown) and when the Payload
  Manager's slot holds another host build than the data folder, the one Start at boot then runs.
- **Diagnostics hides a device's name only as a whole word.** A paired device named like a common word also replaced
  that word inside longer ones, and each tag made the line longer. A name next to punctuation, `_` or an accented letter
  is still hidden. This also applies to the web page's report and its masked log download.

## 0.6.7-beta.1 (2026-11-19, pre-release)

### Changed

- **A stuck capture is said plainly and no longer retried** (issue 56). Rarely, the console's own capture path gets stuck:
  `OpenVideo` returns -1 for every open, the console's recording and Remote Play fail too, and only a console restart
  frees it. The host tried other modes and kept reopening for 20 s, and every new stream did the same. Now it stops at
  the first -1 and `sunshine.log` says to restart the console. Each new stream still tries once: the sound no longer
  opens a second capture of its own. The app's home screen says to restart the console too (also for a 0.6.6 host), and
  Diagnostics adds that only a console restart frees the capture.
- **Lower latency at 60 Hz output.** When the capture started less than about 4 ms before the screen's next refresh, the
  console added one frame (16.7 ms) to the picture for the whole stream: about a third of the streams measured. The host
  now learns the refresh timing from the frames it reads and, when a capture could start in or near that window, waits
  less than one refresh so that it starts well before one. The timing comes from the frames of a running or recent
  stream: after a stream of a minute and a half or more it holds for half an hour, after a shorter one for about twenty
  times its length. At 120 Hz or any other output rate nothing changes. `start_phase = 0` in `sunshine.conf` turns it off
  (README, "Streaming").
- **UPnP takes only its own rules** (issue 59, PR 60 by EnriqueWood). A rule the host renews or removes must be one it
  recorded when it added it, and the router must still show it with the same destination, port and description; a
  failed or unclear answer changes nothing. Leased mappings are recorded too, so after a crash or rest mode the next
  start renews them. A router that drops a request now and then is asked again, and at stop each router is cleaned up on
  its own, so a slow one no longer uses up the 3 seconds of the other.
- **The kernel log stays at info in the normal build too.** With Log level Debug or Verbose, debug lines went to the
  kernel log as well, about 5 ms each; on 10.20 that slowed the sound. They still go to `sunshine.log`.
- **The app's home screen explains a white picture on Windows** (issue 57): when H.264 comes in more slices than
  Moonlight's hardware decoders on Windows take (34 on firmware below 11), it says to set Video decoder to Force software
  decoding. A firmware without `sceAvcap2ReadVideo2` (8.60 looks like one) says so in `host_diag.log` when HEVC fails.

### Fixed

- **A device that joins a running stream gets its first keyframe.** Frames were numbered from 0, and Moonlight drops frame
  0: a joining device waited for the next keyframe (about 0.35 s), and every stream lost its first frame.
- **One keyframe at a stream's start and at a join.** A stream started with two: the host asked the encoder for one
  although a capture that opens sends one first. It still asks where the open reads that frame itself (H.264 below 11.00,
  an experimental mode's first open). A device that joins brought three keyframes to the channel, now one; each one more
  was a larger frame for every device there. After a game starts or closes, the host now asks for a keyframe at once
  where the reopened capture's own one doesn't reach the stream (H.264 below 11.00).
- **No second keyframe for one request.** A keyframe request that arrived while the capture was reading the keyframe it
  had asked for counted as a new one, and about one keyframe in 35 under loss was sent twice.
- **The app's Save writes only the settings changed on the page.** It wrote every setting it had read, so a setting
  changed meanwhile on the web page, or the file on a title without `/data` before the host ran, was put back.
- **The app's Restart host waits for the old host's UPnP cleanup** when UPnP is on, so the new host doesn't map ports the
  old one is still removing. The app's diagnostic report shows the end of `sunshine.log` however large it is (a log over
  4 MiB gave "no file").
- **UPnP:** a rule created again after a restart gets its record again; the leftover cleanup at start ends at a stop and
  skips a router that doesn't answer (with UPnP off it could hold up a stop); a failed answer for the router's internet
  address no longer removes the forwarding on the router in front.
- When the client leaves while the capture reopens (a game starting or closing), the host ends quietly instead of logging
  an error.

## 0.6.6 (2026-11-13)

### Changed

- **Clients over the internet get large frames more slowly** (issue 37). 0.6.5 sent up to 32 kB of a frame at once and
  the rest at four times the stream's bitrate: at 1080p and 15 Mbit/s that is 60 Mbit/s, more than the console's upload
  in the report, and over Tailscale the picture froze in waves. Now up to 16 kB leave at once and the rest at twice the
  bitrate, still within 100 ms. `internet_pace_percent` (200) and `internet_burst_kb` (16) in `sunshine.conf` change both
  for a path that needs it (README, "Playing over the internet"). A client on the LAN is not paced, as before.

### Fixed

- **No sound over ps5-tailscale** (issue 37). Moonlight pings the audio port as soon as the stream is set up, and the host
  opened its stream ports only a few steps later. The console answered the first ping with "port unreachable", and
  ps5-tailscale's relay then stopped passing the host's sound back for the whole stream, while the picture came through.
  The host now opens the ports at the first setup step. Reported to ps5-tailscale as well
  ([holdmysocks/ps5-tailscale#10](https://github.com/holdmysocks/ps5-tailscale/issues/10)).

## 0.6.5 (2026-11-11)

### Security

- **A malformed request could stop the host.** One request on the stream port with a body in chunks, cut off inside a
  chunk, ended the host; it needed no pairing. The stream ports now take no request body at all, which GameStream never
  sends, and keep serving after an error on one connection.
- **A request could end the web page's server.** A body in chunks with a chunk size near 2^64 got past the size limit
  (the check added two numbers that wrapped around) and ended the page's HTTPS server, without a login; the page came
  back after about 10 s. The stream ports were not affected. Found by the new fuzz target for the HTTP library.
- **Device limits use the request's own connection.** The limits of a device (profiles, hidden apps, console menus)
  were judged by the certificate of the last TLS handshake, so a limited device could be taken for another paired
  device that connected at the same moment.
- **Pairing only at home.** Pairing is refused from internet addresses unless **Pair over the internet** is on (off by
  default); pair on the console's network or over Tailscale. A pending pairing belongs to the address that started it,
  so another device can no longer end or block it, and one address can have at most two pending. Pairing device names
  are limited to 128 bytes.
- With **Quit closes the game**, a device closes only a game it started, unless it is trusted.
- With encryption **Required**, clients that would send their input under the old control-stream encryption are refused.
- `serverinfo` over plain HTTP no longer tells internet addresses the running game or the console's LAN address, the
  report port answers only the LAN and Tailscale, and a hidden app's cover is not served to devices it is hidden from.
- Port mappings a router keeps without a time limit are removed at the next start after a crash, also with UPnP off.
- The control socket's development switch `control_lan` shows as a warning in the log, the app and the web page, and an
  idle client of the control socket is let go after 30 s.
- **Logs and report hide more.** Public addresses (IPv4 and IPv6) are masked in every build as `<public-1>`: before, the
  normal build wrote the router's internet side from UPnP and the address of a stranger who tried to pair. The report
  masked no IPv6 address, and the values that tie a stream's UDP packets to it were readable in the debug log. The debug
  build and the report now mask the home's addresses by kind (`<lan-1>`, `<tailscale-1>`), host names, and the ids and
  device names a client sends, with the same tag for the same value. See "What the files hide" in the README.
- miniupnpc: fixed a one-byte read past the end of a router's answer (CVE-2026-110655, CVE-2026-110656; only with UPnP on).
- A `sunshine.conf` sent through the app's file bridge can no longer hide a path key behind a lone carriage return or a
  list: the check reads the file the way Sunshine does.

### Added

- **PS and a held PS from Moonlight on iPhone and iPad**, which has no PS button: neither its on-screen controller nor
  the bar above its on-screen keyboard (three fingers on the screen) has one, nor F1. Windows+Esc is PS and
  Windows+Shift+Esc holds it for 650 ms, for the screens that ask to hold PS. They work with the keyboard as a controller
  and on the device's own controller (on-screen or Bluetooth), with the same rules for who may press PS. When a
  controller of Moonlight for iPhone or iPad joins that may press PS, the console says how, once per device. The host
  tells it by the User-Agent of its launch (Sunshine patch 0033). See "Keyboard and mouse as a controller" in the README.
- **Error correction in the Settings** of the app and the web page: `fec_percentage`, the share of repair packets for
  the video (20 % by default, 0 to 80). More of it survives more loss on a bad network but leaves less of the bitrate
  for the picture.
- **Web page: Settings in the app's groups** (Host, Playing, Network, Experimental), from the same list. The Experimental
  firmware switches show as in the app ("Verified here", "No effect here") and are still changed in the app.
- **Web page: masked log download.** Logs offers "Download masked" (addresses, device names and game titles hidden as in
  the report) before "Download raw", says that the raw file is not for an issue, and has a filter by text and level.
- **Web page: stream trouble in one line.** A stream whose device keeps asking for new pictures after lost frames, or
  that is sent far above what it asked for, gets a plain line, with the numbers behind a button.
- **Debug log: what the host costs and what the sound does.** With `min_log_level = debug`, every 5 s a `Host load:`
  line (CPU, wakeups and page faults per thread group, memory) and a `PS5 audio:` line (packets and level read from the
  console, frames passed on to the streams as sound and as silence). The debug build also times a few basic operations
  at its start (`perfcheck` lines).

### Changed

- **Web page, use without a mouse or with a screen reader:** named buttons per device, tabs and messages that work from
  the keyboard, announcements for pairing requests and stream trouble, stronger colours in the light theme, no moving
  parts with "reduce motion", no sideways scrolling on a phone.
- The web page's log download takes only `sunshine` and `diag` as file names (anything else meant `sunshine.log` before).

### Fixed

- **Streams over a slow or lossy link no longer get stuck asking for new pictures** (issue 37). Over mobile data and
  Tailscale, every large frame lost its end on the way, the client asked for a new picture, and that one was lost too:
  up to five a second, at two to three times the bitrate the client chose. To a client over the internet the host now
  sends large frames, such as a new picture, spread over up to 100 ms at no more than four times the stream's bitrate,
  in bursts of at most 32 kB. A request that comes while a new picture is on its way is answered by that one, and
  every other request at once, as before. On a LAN every frame goes out as before.
- A stream no longer ends at its start when the console's video output loses its mode right then for more than a second,
  as while a game comes up behind the console's welcome screen (seen on 13.00). The host now waits for the new mode with
  the time it has left; a start takes 2 s at most, as before.
- A stream that ended while its last frames were still on their way to the network could make the host use memory it
  had already freed.
- A send that failed on the console no longer sends the same video packets twice or holds up every stream for up to a
  second.
- **The app's Settings show every option again** (0.6.0). Since UPnP joined the settings, the page placed the options by
  position: "PS for all players" landed among the Experimental switches and was locked as if it were one, "150 Mbit/s"
  on 10.x showed no value and no help, "Below 1080p" was not locked on firmware where it is verified, and Surround was
  missing. The page now lays the options out from their list, in groups, all on one screen.
- The web page no longer shows a stream sent far above its asked rate in green.
- A lone surrogate escape in a game's `param.json` no longer puts invalid UTF-8 into the app list, and a mouse wheel
  report can no longer overflow the step count.
- **A device gets its profile back after 45 s** (issue 52). When a player left and their profile stayed signed in because
  it was in front on the console, most often because their game was still open there, the host forgot it had signed it
  in. Coming back later than 45 s, their controller could only watch, and the console asked to sign the profile out
  first. Now the host keeps that profile for the device, which can join it again at any time, until someone signs it out
  on the console. A profile someone signed in on the console is still blocked, as before.
- **A device with its own profiles can start a game while nobody is in front on the console.** With nobody signed in, the
  console refused the start with `0x8094000A` (it starts a game only while a profile is signed in), and the device's
  profile was signed in a moment later, for its controller. Now the host starts the game for the device's profile, signed
  in first if it isn't. If the console's "Press the PS button" screen still covers the game, the device's controller
  presses X once to close it. While that game stays open (the stream ended without Quit), the host doesn't sign the
  profile out, as the console would then suspend the game and refuse to start any other; it does once the game is closed.
  Nothing changes for a device that can choose any profile, or while someone is in front. A device with its own profiles
  that starts streaming while no other device does and nobody is in front is greeted with "Welcome, <profile>! Press any
  button to start", as Moonlight's on-screen controls have no PS button and add their controller only at the first press.

## 0.6.0 (2026-11-09)

### Added

- **UPnP port forwarding** (PR 43, off by default): with `upnp = 1`, or the switch in the app's and the web page's
  Settings, the host asks the router to forward the six stream ports to the console, renews them every 2 minutes and
  removes them when it stops. Behind two routers it forwards through both. The web page's Status shows the router, its
  internet side and every port that couldn't be forwarded. See "Forwarding the ports by UPnP" in the README.
- **Console menus per profile** (PR 38): Devices → Console menus on the web page chooses which console profiles reach the
  console's own menus from Moonlight (Settings, system update, PSN sign-in). Controllers of the other profiles lose PS and
  Create and wait while no game is in front, and only a device with a chosen profile, or a spectator, gets "PS5 Screen".
  Until you choose, everything stays as before. The control socket gets `MENUS` and `SETMENUS`. See "Console menus" in
  the README.

### Fixed

- **10.x: a title with a 1080p output no longer turns 1440p and 4K off until the host restarts** (issue 39). With the
  Experimental switch for larger modes, the first such stream is a trial. When the console refused it at `OpenVideo`
  with `0x81950008`, which it answers while an app in front (VLC for PS5, for example) has a 1080p video output, the host
  counted that against the switch. Now that stream gets 1080p as before, and the next stream asks for the larger mode again.
- **A stream that falls back from 1440p or 4K to 1080p gets 1080p's share of the bitrate** (issue 39): 9/16 of the client's
  rate from 1440p, a quarter from 4K. On 10.x the encoder's QP follows the bitrate, so the fallback cost the client as much
  as the larger picture. A smaller mode falling back to 1080p keeps the client's rate.
- **A running stream no longer changes its size** (issue 39). When a game or app took the capture mid-stream and the
  console's output then refused the stream's mode (an app with a 1080p output in front of a 4K stream), the host reopened
  at 1080p. Moonlight for Windows doesn't set up its decoder anew for that, and the picture stayed broken. Now the host
  ends the stream instead: Moonlight shows "Connection terminated", and starting the stream again gets what the output
  takes. A game with a 1080p output (Black Myth: Wukong on 10.20) does this when it's launched from Moonlight at 4K. While
  a title starts or closes and the output has no mode yet, the reopens wait for it as before, now for every mode, not only
  below 1080p.
- **10.x: HEVC without HDR no longer loses the capture in a loop at 20 Mbit/s and above** (issue 50). Firmware 10.x has
  no rate fields, so the host sets the encoder's QP from the client's bitrate. On its finest step, 21/25, HEVC 8 bit with
  a moving picture failed every read shortly after each open (`capture lost (4), reopening`), and the stream often died.
  HEVC 8 bit now stops at 24/28, which held at 1440p and 4K and with a moving clip at 1080p (39 to 140 Mbit/s in the
  reporter's runs). Animated noise at 1080p still lost it at 24/28, so when two opens of a stream in a row lose the read
  that way within 120 frames, the stream's next opens go one QP step coarser (up to 30/34; `sunshine.log` says so once per
  step). H.264 and HEVC HDR keep 21/25; 13.00 is unaffected.

## 0.5.0 (2026-11-07)

### Added

- **Console profiles per paired device:** the web page sets which console profiles each paired device plays as: only
  those (the console doesn't ask "Who's using this controller?"), none (it only watches), or, as before, any (marked
  Risky, with a notice and trusted devices). The host signs profiles in and out as needed, a player switches with
  Ctrl+Backspace or by holding L1+L2+R1+R2, and a device with its own profiles gets its own keyboard and mouse, in its
  profile. The control socket gets `USERS`, `PROFILES` and `SETPROFILES`. See "Profiles per device" in the README.
  Errors fail closed: a damaged line in `device_profiles.txt` makes its device a spectator, and while the file can't be
  read every device only watches, rather than getting a free choice.
- **Hide apps from devices you don't trust** (issue 36): the web page's new **Apps** hides a title, a store for example,
  from every device that isn't trusted. It doesn't see it in Moonlight, and the host refuses to start or resume it, also
  by an app ID the client remembers. Trusted devices, and PS5 Screen, are untouched. The control socket gets `APPS` and
  `SETAPPS`. See "Hiding apps" in the README.
- **A debug build in every release** (issue #28): `PPSA47989-debug.zip` and `prosperosunshine-<version>-debug.tar.gz`, built
  by CI from the same commit as the normal build. Install it, reproduce a problem once, post the Diagnostics report, and go
  back to the normal zip; it isn't meant for daily use. It logs at `debug` by default (the kernel log stays at `info`), writes
  a `->` line to `host_diag.log` before each call that can hang, checks the firmware, the ResourceArbitrator, the ports, mDNS
  and one capture open at start, writes a stats line per stream every 5 seconds, masks addresses and holds back floods of
  similar lines, and can send its lines to a syslog server you name (`remote_log`, off by default). Its version reads
  `<version>-debug` everywhere, and CI keeps its line info for crash addresses (README, "Debug build").
- **CI builds both flavors and the app**, and on a `v*` tag attaches `PPSA47989.zip`, `PPSA47989-debug.zip` and both release
  archives with their SHA256 to a draft release.

### Changed

- **`host_diag.log` keeps more:** each line starts with the milliseconds since the host started (`diag_timestamps = 0`
  turns that off), the file grows to 1 MiB and then moves to `host_diag.log.1` instead of starting over, and the last run's
  file is kept as `host_diag.log.1` when the host starts again. The diagnostics report shows the end of both.
- The firmware probe's report also masks IPv6 addresses.

### Fixed

- **At debug level, `sunshine.log` no longer holds secrets:** Sunshine logged each request's arguments, among them the
  stream's encryption key and the pairing handshake, and the client's certificate. Their values are now `<hidden>` and
  `<certificate>`.

## 0.4.2 (2026-11-07)

### Added

- **Touchpad on a controller without one:** View and Menu (Select and Start) pressed together are the touchpad click, the
  map or inventory in most games, on controllers whose client reports no touchpad. Neither Create nor Options goes out
  for them, nor the PS that holding View makes. An Xbox Series controller's Share button is the touchpad click too, where
  the client passes it on (Moonlight for Windows doesn't). Before, an Xbox controller had no way to press the touchpad.

### Fixed

- Right after a stream, Moonlight could show "PS5 Screen" as still running and offer to quit it; confirming that left
  Moonlight on "Quitting PS5 Screen..." for good. The host listed the app as running for the moment the stream's capture
  took to close (100 to 400 ms), just when Moonlight asks. Now it is no longer listed once the stream ends.

## 0.4.1 (2026-11-07)

### Added

- **Firmware 9.60:** its own capture record (`0x2c0`) and QP fields (`cfg+0xac`/`+0xb0`), measured with the firmware probe
  on a PS5 with 9.60, and the probe's opt-in phases `ratesearch` and `qp` that found them. Not tested here; 9.60 stays
  unverified, and firmware below 9 gets the same record as a guess. Records for 10.x and 13.x are unchanged. Thanks to
  @IlushaKAI (#30).
- **The app without `/data`:** where a title's sandbox has no `/data` (seen on 9.60), the app reaches its files through the
  running host (`FILE` and `INSTALL` on the control socket, from the console itself only, a fixed list of files, no
  credentials, and `sunshine.conf` without keys that point the host at other files). Thanks to @IlushaKAI.

### Fixed

- The control socket closes a connection that starts with an HTTP request line. Before, a web page in the console's
  browser (or, with `control_lan`, on any PC in the network) could send a POST whose body lines the host ran as
  commands, such as `WEBLOGIN SET` or `AUTOLOAD`.
- The web page answers `http://` with a redirect to `https://` on the same address and port. Before, the host closed the
  connection, and browsers showed an empty response (`ERR_EMPTY_RESPONSE`, #31, thanks to @natkokrasevac).
- The host's process is called `ProsperoSunshine` instead of `payload.elf`, so the Payload Manager's list of running
  payloads shows which one it is (#32, thanks to @natkokrasevac).

## 0.4.0 (2026-11-06)

### Added

- **A web page to control the host** from a phone or PC, so nobody has to leave the game for the app: the host's status,
  version and firmware, the PIN for a pending pairing, the running streams with "End stream" per device, renaming and
  removing paired devices, the settings (without the Experimental switches, which stay in the app), the end of
  `sunshine.log` and `host_diag.log` with a download, the same diagnostic report as the app's (scrubbed for a public issue),
  and a host restart. It is off until you set a user name and password
  under **Web page** in the app's Settings, and the app can turn it off again. Then it is at `https://<console-ip>:47990`
  (the base port plus one) with the host's own self-signed certificate, so the browser warns once. It answers only the LAN
  and Tailscale (100.64.0.0/10), and comes back after rest mode like the other services. Don't forward 47990 to the
  internet. After 5 failed sign-ins from one address it waits 30 seconds, doubling up to 15 minutes, and after 20 from all
  addresses together every address waits the same way until the next good sign-in; failed sign-ins are
  logged with the address, never the password, and the password is stored only as a salted PBKDF2-SHA256 hash. The control
  socket has `WEBLOGIN [SET <user> <password>|ON|OFF|FORGET]` for it (GitHub issue #21, thanks to @EnriqueWood for two
  rounds of testing on 10.20 and the iPhone). Measured on 13.00, and the page
  was checked in a phone's browser.
- **After a tester's round on 10.20 (PR #27):**
  - "Restart host" on the page no longer has the host send itself to the loader while it is still going away; once on
    10.20 that hung the console. The host hands a small helper to the loader and stops, and the helper starts the host
    once the old process is gone, as the app does.
  - The page has its own certificate (serverAuth, the console's addresses, 825 days, renewed by the host), so iPhones show
    a plain warning instead of refusing. Moonlight's pinned certificate stays as it is.
  - Turning the page off in the app keeps the login for **Turn on**; **Forget login** removes it.
  - Deny a pending pairing, on the page and in the app (`CANCELPIN`): Moonlight hears that the operator cancelled it, and
    the device can ask again right away instead of getting "a pairing session already exists" for 5 minutes.
  - **End stream** on the Devices tab too, and it offers to unpair the device as well; the round trip is coloured (below
    40 ms, up to 80 ms, above).
  - After **Save** the page offers to restart the host, and a banner stays while saved settings aren't applied yet.
    Notices stay at the top of the window.
  - In the app's keyboards R2 is **Done**, and R3 shows the web page's password while it is typed.
  - Clients over ps5-tailscale all arrive as 127.0.0.1, so they share one lockout; the log and the README say so.
  - **End stream** asks once, with three answers: **End and unpair**, **Only end stream** and **Cancel**. It used to ask
    twice in a row.
  - **Remember me on this device (30 days)** on the sign-in, off unless ticked. Such a session outlasts a host restart
    and a closed tab; the host keeps only a hash of its token. Changing or forgetting the login, turning the page off and
    **Sign out** end every remembered session.
  - The video sent is coloured against the bit rate asked for, like the round trip: from 85 % good, from 60 % fair,
    below that poor. A still picture needs less, so the colour waits for the first 10 seconds and says so in its tooltip.
  - The app's home screen counts the paired devices from the running host, as **Manage** does, so a device paired on the
    page shows up there right away instead of after **Reload**.

### Fixed

- **A broken `sunshine_state.json` no longer stops pairing.** After a console hang a tester's file was all zeros; from
  then on the host advertised an empty `uniqueid` and never saved a new pairing again. The file is now written to a
  temporary file, synced and renamed over the old one, so a cut leaves the old or the new file. One that can't be read is
  kept as `sunshine_state.json.corrupt` and the host starts over without pairings (PR #27).
- **An unpaired Moonlight no longer fills `sunshine.log`.** Moonlight asks for `/serverinfo` every few seconds, and each
  failed certificate check logged a warning. Now it is logged once per client certificate, with its address, and then at
  most every 10 minutes.

## 0.3.4 (2026-11-06)

### Fixed

- **"Who's using this controller?" no longer gets stuck.** Some clients announce a controller that never sends anything,
  such as Steam Input's virtual controller next to the real one on Windows, or the on-screen controls on iOS. The console
  asked who uses it, and only that controller could answer, so the dialog stayed on screen and blocked everything. Now a
  guest's controller appears on the console only once it is used (a button, a trigger or a stick pushed a quarter of the
  way), so one that is never used never asks. The host's controller still appears right away (thanks to @Darksk0pe for
  reporting and testing, issue #26).

## 0.3.3 (2026-11-06)

### Added

- **A friend without a controller can play with keyboard and mouse** (thanks to @EnriqueWood, PR #20). While a device has
  no controller, its keyboard and mouse become a controller of its own instead of going to the console's keyboard and mouse, which few games take. If you
  already play with keyboard and mouse on a PC, the controls should feel like home: W A S D move, the mouse turns the
  camera, the mouse buttons are the triggers, Esc pauses, Tab opens the map. It takes a player slot like a controller,
  from the first key or mouse button that is one of its buttons (moving the mouse alone doesn't, so someone who only
  watches takes no slot), and the console asks "Who's using this controller?" unless its device is the host. PS (F1) and
  Create (F2) work for the host only, unless **PS for all players** is on. Moonlight's own shortcuts (Ctrl+Alt+Shift and a
  key) stay Moonlight's. The arrows, Enter, Backspace and Esc walk menus the same in every profile, and holding the key
  right of the space bar (right Alt, AltGr, a Mac's ⌘) gives the menu keys: `standard`'s, with W A S D on the D-pad, which
  every menu takes.
- **Seven profiles, one per way of playing:** `standard`, `action` (third-person and souls-likes: Space jumps, Shift
  dodges, Ctrl walks), `shooter` (Shift runs, C crouches, R reloads, the wheel changes weapon), `driving` (W and S are
  throttle and brake and ease in, A and D steer), `fighting` (W A S D on the D-pad, U I O / J K L the attacks),
  `platformer` (arrows and Z X C) and `sports` (the right stick also on the numeric keypad). Pick one with
  `keyboard_mouse_profile` in `sunshine.conf`; the tables are in the README.
- **A vehicle layer for open worlds:** in `standard`, `action` and `shooter`, Caps Lock turns W and S into throttle and
  brake, A and D into steering and Space into the handbrake, for games where you walk and drive (GTA, Cyberpunk, Far Cry),
  and its light shows when it is on. The other keys and the mouse stay as on foot.
- **The profile by game (advanced, off by default):** with `keyboard_mouse_profile_by_game = 1`, the game in front picks
  the profile from a map of about 3,000 PS4 and PS5 games the host carries, made from Wikidata (CC0) by
  `tools/title_profiles.py`: Gran Turismo 7 drives, Tekken 8 fights, Elden Ring plays as action. With no game running
  (none open, not even suspended behind the home screen) the keys are the menu keys whatever the profile, so W A S D move
  on the home screen.
- **Your own list:** `keyboard_profiles.txt` next to `sunshine.conf` picks the profile per title, for any title ID, also
  homebrew and forwarders (say, your own Mario Kart 8 Deluxe forwarder as `driving`), and holds profiles of your own with
  some keys changed. The host writes your installed games into it as comments, each with the profile it would get.
  `docs/keyboard-profiles.md` has every table and the file's format.
- **A controller connected later takes that player's place quietly.** It gets the same slot and user, so the console
  doesn't ask again; from then on the keyboard and mouse are the console's keyboard and mouse again. If it drops, the
  console says so, and the next key takes a controller again. A second controller on that device is a new player.
- **The mouse sensitivity, set while playing:** Ctrl+Alt and the wheel turn it up or down a step, from 10 % to 1000 %.
  Nothing shows on the console, which everyone streaming would see. The host keeps it per device and profile, as it
  depends on the device and the game.
- **Settings in `sunshine.conf`:** `keyboard_mouse_pad = 0` keeps the old behaviour, `keyboard_mouse_profile` picks the
  profile, `keyboard_mouse_sensitivity` (in percent, 100 by default) is where a new device's mouse starts. Not in the app
  yet.
- **A firmware probe for firmware nobody has measured yet** (thanks to @EnriqueWood, PR #25). `firmware_probe.elf` in the
  release archive collects in about 2.5 minutes what the host needs on a new firmware: the capture record, the encoder's
  quality fields, which modes and codecs open. It never runs during a stream, stops the host for its run and starts it
  again, uploads nothing, and masks addresses in its report (`/data/prosperosunshine/firmware_probe/report.txt`). Send it
  to the ELF loader (port 9021) when asked to in an issue; `docs/firmware-probe.md` has the details.

### Fixed

- **Surround sound when a wider stream joins** (thanks to @BuffMcBigHuge, PR #16). If a stereo stream opened the audio
  channel first and a 5.1/7.1 client joined later, the reader now reopens the 12-channel bed instead of leaving the new
  client with stereo in the front pair.
- **Malformed audio packets are dropped.** A packet whose size does not fit the channel count is no longer split into the
  wrong number of frames.
- **The host no longer crashes when another program holds a stream port.** If UDP 47999 (the control port) was taken,
  Sunshine's code read a null pointer while setting up the stream and the whole host went down; Moonlight showed "RTSP
  handshake failed" (issue #24, firmware 11.40). Now the stream fails cleanly, the host keeps running, and `sunshine.log`
  says which port is busy and why (`ENet couldn't open UDP port 47999: Address already in use`).

## 0.3.2 (2026-11-05)

### Changed

- **The host role belongs to a device, and guests lose Create too.** Until now the controller in the first slot played as
  the console's user and had PS, so when its device left, whoever got that slot next took both over. Now the host is the
  device whose controller came first while none was connected. When it leaves, nobody inherits the role, and its next
  controller takes it back, also after a reconnect; once every controller is gone, the next device is the host. Guests can
  no longer press Create either, since its menu captures and broadcasts what the console shows. **PS for all players**
  in the app's Settings still gives both to everyone (GitHub issue #15).

### Fixed

- **Firmware 13.40: the capture opens.** 13.40 refused 13.00's capture record at `OpenVideo` (`0x80c70010`), as 13.60 did
  before 0.1.5. It now gets 13.60's record, as does any version between 13.40 and 13.60. A tester confirmed it on 13.40
  with a test build of this change: `OpenVideo` returns 0 and Moonlight on Android shows the picture with H.264 (issue #14).
  Not tested here. Firmware 13.00 and every other version keep their record byte for byte.

### Known limits

- **The slice fields from 0.3.1 do nothing on 10.20.** A contributor measured it on a PS5 Pro: the console accepts them and
  still cuts every 1080p H.264 frame into 34 slices, so Moonlight on Windows with hardware decoding still fails on H.264
  there. The fallback doesn't help either, since nothing is refused. Use HEVC on 10.x; it has 17 slices and decodes in
  hardware. Where 10.x takes the slice count is being looked into.

## 0.3.1 (2026-11-04)

### Added

- **Surround sound, as an experimental switch.** Turn on **Surround** under **Experimental** in the app's Settings, and a
  Moonlight that asks for 5.1 or 7.1 gets the console's multichannel sound instead of stereo. Which of the console's channels
  goes to which speaker is not verified yet: the console here outputs stereo, so in every test only front left and right
  carried sound. With a 5.1 or 7.1 system you can help: the host logs the level of each of the console's 12 channels every
  30 seconds. Off by default; a client that asks for stereo, or a second device next to a surround one, gets stereo as before.

### Changed

- **H.264 on firmware 10.x asks for 4 slices per frame.** 10.x cut every 1080p frame into 34 slices, more than the hardware
  decoders on Windows take (a white picture there). The host now sets the slice fields Remote Play uses. If the firmware
  refuses them, the host opens the stream without them as before and leaves them out until it restarts. Not tested on 10.x
  yet: `host_diag.log`, and with it the app's Diagnostics report, says `first frame has N slices`, and a report with that
  line helps.
- **The Experimental row has room for six switches.** "HDR (10 bit)" and "150 Mbit/s" are the shorter names of two of them.

## 0.3.0 (2026-11-04)

### Added

- **Only player 1 can press PS.** A friend can no longer leave your game, open the control center or reach the console's
  settings by accident (or on purpose): the PS button works only for the controller that plays as the console's user. Every
  further player's PS press is ignored, also the "hold Select" PS on a phone. The new setting **PS for all players** in the
  app's Settings (off by default) gives it back to everyone.
- **The app shows what really reaches each device.** In the list of streams, every device shows the bitrate it actually
  gets, the round-trip time to it, and how often it lost a picture and had to ask for a new one, so you can see who has a
  weak connection. The control socket's `STREAMS` has them as `sent_kbps`, `rtt_ms` and `recoveries`.
- **A section on playing over the internet** in the README: which ports to forward, the bitrate, and that a friend who asks
  for 720p gets a capture channel and bitrate of their own.

### Changed

- **A friend who joins sees the picture sooner.** The keyframe a joining device needs went out before its client was ready
  for it, so the picture started only when Moonlight asked again after 2 seconds. The host now sends two more, and the
  picture comes after about 0.4 s.
- **Taking a channel over no longer pauses the picture.** When the device holding a capture channel leaves, the next one
  now takes the open channel as it is, instead of closing and reopening it (a pause of about 185 ms).
- **The settings page has two rows of four,** to make room for the new setting. The encryption settings are now called "LAN
  encryption" and "Internet encryption".

### Tested

- **Several controllers on one device** are separate players: measured with the test client, and a contributor played with
  two controllers on one Moonlight client on 10.20.

## 0.2.4 (2026-11-04)

### Added

- **The app shows who is streaming, and can end one device's stream.** While someone streams, the home page has a
  **Streaming now** card: each device with its name, codec and HDR, resolution and frame rate, bitrate, how long it has
  been streaming and how many controllers it has, and in its list also the address. Select a device there to end its
  stream, after a confirmation; the game and the other devices' streams go on, and the device stays paired. For a device
  that joined another's stream, it shows the picture it really gets, not what its Moonlight asked for. The control socket
  has two new commands for it, `STREAMS` and `ENDSTREAM <uuid>`.
- **Each device can get its own codec, dynamic range or resolution.** A second device that asks for another codec, HDR
  where the first has none (or the other way round), or another resolution up to 1080p now gets a capture channel of its
  own next to the first, instead of the first stream's mode or a refusal. A device that asks for the same mode as a running
  stream still shares its picture. There are at most two channels; a third device joins the one with its codec and dynamic
  range. `STREAMS` tells which channel each stream uses (`channel=0|1`).

### Changed

- **Paired devices marks every device that streams.** With two players, the list showed only the device that started or
  joined last as streaming.

### Fixed

- **HDR streams tell the client their colour space.** The host sent the HDR metadata as zeros, and Moonlight for Windows
  passes these on to the display, where a tester saw oversaturated colours with hardware decoding. The host now sends the
  usual HDR10 values (BT.2020 primaries, D65 white point, 1000 nits peak), as Sunshine does on Windows. Measured with the
  test client; whether the colours on a Windows HDR display are right is not checked yet.

## 0.2.3 (2026-11-04)

### Changed

- **A stream that takes the capture over keeps the running mode.** When the device holding the capture left, the next one
  reopened it in its own mode, so everyone could jump from 720p to 1080p and a friend on a mobile link got twice the data.
  Now the takeover keeps the resolution, frame rate and bitrate everyone had.
- **A device that can't join is told so before its stream starts.** While a stream runs, the host offers new devices only
  its codec and dynamic range, so Moonlight picks them on its own. A device whose Moonlight still asks for another dynamic
  range is refused at the start with a message Moonlight shows ("Another device is streaming without HDR. Turn HDR off in
  Moonlight to join."), instead of "error code -1" after its stream had started. A client set to H.264 is still turned
  away from an HEVC stream once it has started, since Moonlight can't be made to pick HEVC.

### Fixed

- **Starting or closing a game no longer drops a stream below 1080p to 1080p.** On 10.20 the console's output has no mode
  for 1.6 to 2.1 s while a title that sets its own output (Black Myth: Wukong) starts or closes, and the capture refuses
  every mode until it has one. A reopen gave up after about 1.2 s and stayed at 1080p for the rest of the stream, which a
  PS Vita can't show: its picture froze while the controls kept working. Now a reopen in a running stream keeps a mode
  below 1080p while the output isn't settled, for up to 6 s, and each reopen asks for the client's mode again. A mode the
  system really refuses still falls back to 1080p. The first open of a stream and everything from 1080p up stay as they
  were. Measured on 10.20 with a PS Vita and with Moonlight for Windows at 960x544, 1080p and 4K.
- **A slow grant of the capture no longer fails the stream.** The host gave the console 2 s to grant the capture, though
  Moonlight waits 10 s for the first picture. A tester on 13.60 saw the grant take longer twice in a row, and the stream
  failed. Now the host waits up to 6 s, and the log notes a grant that took half a second or more.

## 0.2.2 (2026-11-03)

### Added

- **A second player from another device.** A stream from another device no longer gets turned away: it joins the running
  one and gets the same picture and sound, in the codec and dynamic range the first stream opened. Its controller is new to
  the console, which asks "Who's using this controller?", so the friend picks a user or plays as a guest (Add User, Quick
  Play). Every controller after the first is asked this way. When the stream holding the capture ends, a joined one takes it
  over. While another device streams, quitting the app in Moonlight ends only your own stream, so a friend who leaves
  doesn't close your game; the last one to quit ends the app as before. Measured on 13.00 with two test clients at once,
  with H.264 and HEVC, a guest signed in through the second one; a game for two players isn't tested yet
  ([#11](https://github.com/Darkatek7/ProsperoSunshine/issues/11)).

### Changed

- **A second controller on the same client is another player too.** Until now every controller played as the console's
  user. Now only the first does, and the console asks who uses each further one.
- **Waking from Moonlight is documented as not possible.** The PS5 ignores Wake-on-LAN packets, and the console stops the
  host in rest mode, so it can't wake the console either. A Remote Play client such as chiaki-ng can
  ([#10](https://github.com/Darkatek7/ProsperoSunshine/issues/10)).

## 0.2.1 (2026-11-03)

### Added

- **Keyboard and mouse:** Moonlight's keyboard and mouse now reach the console as a virtual keyboard and mouse, so you can
  play with them from Windows. They are added the first time you press a key or move the mouse in a stream and removed when
  the stream ends. Keys move the focus in the console's menus and type into text fields while the on-screen keyboard is open,
  Shift included; text sent from a phone's keyboard is typed as on a US keyboard. The mouse moves the pointer and clicks in
  games that support a mouse, measured in Planet Zoo; the console's browser doesn't use one. Measured on 13.00 with the
  test client, which got `--kbm-seq` for this, and used through Moonlight Web. Wheel, the right and middle
  buttons and firmware 10.20 are not tested yet.

### Changed

- **A new stream from the same device replaces its old one.** The console can only capture one stream, so until now a
  second start was turned away while the first still held the capture. A client that retries when its first attempt
  hangs, like Moonlight Web behind a strict proxy, then waited half a minute or more until the old stream timed out. Now the
  host ends the old stream and the new one takes over within a few milliseconds. A stream from another device is still
  turned away.

## 0.2.0 (2026-11-03)

### Added

- Modes below 1080p on firmware 10.20 and 13.00 (thanks to @EnriqueWood): a client asking for less than 1080p gets whichever of 1280x720, 960x540 and 640x360 is
  nearest to its request, instead of 1080p to scale down, so weak clients and Wi-Fi links have less to carry and decode (a PS
  Vita asking for 960x544 gets 960x540; 1600x900 still gets 1080p). Requests from 1080 lines up get exactly what they got
  before, on every firmware. Measured on 10.20: all three start in H.264, HEVC and HEVC 10 bit at 30 and 60 fps; at the QP the
  host sets for 16 Mbit/s, an IDR of the home screen cost about two thirds of 1080p's at 720p, 40 % at 540p and 20 % at 360p,
  and Moonlight on an iPhone got each mode it asked for. If the system refuses one, the stream falls back to 1080p, as 1440p
  and 4K do, so the client gets what it got before these modes rather than no stream. Elsewhere the new Experimental switch
  `experimental_small_modes` offers them; there a mode that is refused before its first picture also stays off until the host
  restarts.
- On 13.00 these modes needed two more things, measured there: HEVC gets a smaller frame budget per mode (`cfg+0x10c`), and the
  bitrate is capped per mode, because 13.00 won't start them with too many bits per frame: 30 Mbit/s for 360p, 60 for 540p and
  120 for 720p, half of that at 30 fps. A client asking for more gets that much, and the small picture stays. Below 1080p,
  `OpenVideo` is repeated 5 times instead of 25, as above 1080p, so that the fallback to 1080p still fits in the time a client
  waits.

## 0.1.9 (2026-11-02)

### Added

- **Paired devices in the app:** the tile on the home page opens a list. Each device shows the mode it last asked for, like
  `1280x720@60`, or that it is streaming now, and it can be renamed or removed, for example a friend's device that shouldn't
  stream any more. Removing asks first and also ends that device's running stream. The list stays in the app, nothing of it goes
  into the diagnostic report. The control socket has the new commands `DEVICES`, `RENAME <uuid> <name>` and `UNPAIR <uuid>`.

### Changed

- Pairing asks for a name after the PIN, already filled in with "Moonlight 1", "Moonlight 2" and so on. Moonlight sends the same
  name from every device, `roth`, so every paired device used to show up as that. A client that sends its own name keeps it as the
  suggestion. Devices already paired keep their names.

## 0.1.8 (2026-11-02)

### Added

- **Quit closes the game**, a switch in the app's Settings (`close_game_on_quit = 1` in `sunshine.conf`), off by default: quitting
  in Moonlight (`/cancel`) closes the game the stream started or found in front, through the system's own close as from the home
  screen, and unsaved progress is lost. After the stream the game stays listed as running while it is in front, as Sunshine on a
  PC keeps its app, so Moonlight offers Resume and Quit and asks to quit it before starting another game. Only `/cancel` closes it, never a stream's end or the host's shutdown. Starting the same
  game again right after waits until ShadowMountPlus has released it. Measured on 10.20 with Moonlight for PC, Android and
  iOS: resume, quit and switching games work, and a close took about 1 s. On 13.00 the same with a test client, not yet with
  Moonlight: a close took 0.9 s in GTA III and 2.3 to 3.1 s in the Mario 64 demo.

### Changed

- Firmware 10.x: the picture is no longer blocky. The encoder there takes no bitrate and was left at its own QP, which sent
  0.3 to 0.4 Mbit/s in a moving game whatever Moonlight asked for. Its QP now follows the client's bitrate: 30/34 (IDR/other
  frames) below 8 Mbit/s, 27/31 from 8, 24/28 from 12 and 21/25 from 20. Measured on 10.20 in GTA III, driving fast, HEVC
  10 bit at 1080p60: about 2, 2.4, 3 and 5.3 Mbit/s on average, with a busiest second of 3.1, 3.7, 5.1 and 10 Mbit/s. The
  encoder still doesn't hold the bitrate set in Moonlight, and busier games will send more.
- The diagnostics report no longer names what you play: game titles and title IDs show as `<title>`. It also no longer holds the
  console's local user ID, which the host's log line for the virtual pads gave away.
- The app's Settings page has a new layout, to fit the new switch: four tiles above three.

### Fixed

- An empty `/mnt/sandbox/<title>_000`, left behind when ShadowMountPlus missed a title's exit, no longer counts as an open
  title. It made the check for a game open in the background refuse every other start with 409.

### Known limits

- Without `close_game_on_quit`, quitting a game from Moonlight for PC's app list, also by picking another game and confirming,
  sends nothing to the host: it reports no running game once the stream has ended, so Moonlight skips its `/cancel` and waits at
  "Quitting…". Other clients are untested.
- The new QP on firmware 10.x is measured only on 10.20 and with HEVC. On 10.40 and with H.264 it is untested.
- The 13.00 tests of the switch and of closing a game used a test client. Moonlight's own Resume and Quit menus were only tried on 10.20.

## 0.1.7 (2026-11-01)

### Added

- Firmware 10.x at 1080p, H.264, and on 10.20 also HEVC (8 bit and HDR): the capture record there is smaller, the encoder
  keeps its own default bitrate, and HEVC starts with `cfg+0x24` alone. Measured on a 10.20 console (issue #2): Moonlight
  streams on Android and iOS (tested with H.264) and on Windows (H.264 and HEVC, also HDR). H.264 there comes as 34 slices per
  frame, more than FFmpeg's hardware decoders on Windows take (32), so Moonlight on Windows needs software decoding for it; HEVC
  comes as 17 and decodes by hardware. Other 10.x versions are untested and get H.264 only.
- An **Experimental** section in the app's Settings, for testers on firmware where a function isn't verified: one switch each for
  HEVC (8 bit), HDR (HEVC 10 bit), 1440p and 4K, and a bitrate cap of 150 instead of 50 Mbit/s, all off by default. They go to
  `sunshine.conf` as `experimental_hevc`, `experimental_hdr`, `experimental_large_modes` and `experimental_high_bitrate`. On verified
  firmware (13.00; 10.20 for HEVC and HDR) a switch shows as not needed and changes nothing. The bitrate switch has no effect on any
  10.x, whose encoder keeps its own rate, and says so. HEVC tries `cfg+0x24` alone first, then 13.00's full setup. A function whose every
  try fails is off until the host restarts, and the host offers H.264, 1080p and 50 Mbit/s again: a lower rate or mode takes over in the
  same stream, while a stream that failed on HEVC or HDR ends and the next one works. The
  diagnostics report lists the switches, each function's result and code, and every try (codec, mode, variant, the step that failed and
  its code), and the Home
  page asks for it to be posted, also after a success. None of this has run on a console yet. The switches come from one list,
  `app/src/psapp/experimental_list.h`, so a new lock starts with one entry there.
- `host version=` in `host_diag.log` and the diagnostics report name the build's commit, so a test build can be told from the
  release. Without git data it says `unknown`.
- When the wait for the capture resource ends without it, `host_diag.log` and the report say which case it was: no answer within
  2 seconds, refused (with the value) or taken away, how long it waited and which resources were active. The report also says outright
  when the firmware is refused because the ResourceArbitrator calls can't be found, which no switch changes.

### Changed

- The bitrate cap is 150 Mbit/s on firmware 13.00, up from 50, and stays at 50 elsewhere. Measured with a test client on wired LAN
  and a noise image at 4K: HEVC follows the setting up to about 151 Mbit/s with no missing frames. Not yet tested with Moonlight or
  in a game, and games may stay well below the setting.
- Firmware 10.20 counts as verified: the app no longer calls it untested, and the host knows its ResourceArbitrator offsets.
  Moonlight on Android, iOS, Windows and Nintendo Switch streamed from a 10.20 console.

### Fixed

- Game audio no longer stays silent after the capture is reopened, as happens when a title starts during a stream. The
  microphone read the session's generation before taking the lock that opens its channel; a reopen in between left the new
  channel marked as old, and every later open failed on it until the capture was reopened again or the stream ended.
- Game audio also comes when the capture isn't available as the stream starts, as can happen while the game picked in
  Moonlight starts. The stream used to stay silent to its end; the audio now retries every half second, as after a later
  loss. Not yet seen on the console.
- Picking a game in Moonlight while another one is in front now fails the launch instead of reporting success. The host still
  doesn't close the game in front; before, Moonlight named the game it asked for while the stream showed the other one. "PS5
  Screen" streams whatever is in front.
- A game picked in Moonlight no longer starts while another one is still open in the background. A game opened before the
  settings app stays open behind it, and once the app has closed, the system no longer reports it as running. Starting another
  title could close it, so the launch fails with 409 as with a game in front. The host reads this from `/mnt/sandbox`.
- A start refused while ShadowMountPlus still releases a title (`0x80940033`, about a second after the settings app closed
  itself, seen once on firmware 10.20 with ShadowMountPlus 1.7beta11) is retried for up to 3 seconds when nothing else is
  open. The retry itself is not yet seen working: in the next try the first start went through.

### Known limits

- The Experimental switches have only run on firmware 13.00, where they change nothing. On other firmware they are untested.
- Firmware 10.40 is unconfirmed. One report from 0.1.6 failed waiting for the capture resource, and the 10.x change has not been
  confirmed to run there.
- Rest mode with a game open and a stream running can still leave the host unreachable until it is restarted. End the stream first.

## 0.1.6 (2026-11-01)

### Added

- The console's installed games appear in Moonlight's app list with their covers, after "PS5 Screen". Picking one starts it.
  The host never closes a game: quitting in Moonlight ends the stream only, and with another game in front the new one doesn't
  start.
- HDR: HEVC Main 10 in BT.2020 and PQ when the client asks for it, up to 4K. Measured with the test client and seen on one real
  setup, Moonlight on an HDR TV at 4K in one game. The host sends no HDR metadata, because the capture provides none. `hevc_mode = 2`
  in `sunshine.conf` turns HDR off.
- Touchpad and motion sensors of the Moonlight controller reach the console's virtual pad. Measured as a title reads them; not yet
  in a game that uses them.

### Changed

- The capture check that told users to turn HDR off was about PS VR, as the system's own names for those bits show. The app's message
  now says so.

### Known limits

- Rest mode with a game open and a stream running: in one test the console and the game came back, but the host stayed unreachable
  until it was restarted. End the stream before rest mode.
- Waking the console from Moonlight did not work in the one try, from a PC in the same network.

## 0.1.5 (2026-11-01)

### Added

- HEVC at 1440p and 4K on firmware 13.00, when the client asks for it. The console's fallback to 1080p in some titles applies
  here too. Measured on the home screen, in a quiet game scene and with noise in the console's browser; not yet during active play.
- First attempt at firmware 13.60, for H.264 at 1080p: the capture record there is larger. The layout comes from public projects
  that run on 13.60, and it's untested here, because no 13.60 console is available.

### Fixed

- HEVC no longer skips frames after a key frame or an oversized frame: the frame budget is now as large as the encoder accepts, and
  the bitrate still holds. Measured longest gap under load: about 19 ms, was 33 to 37 ms.
- A 1440p or 4K request falls back to 1080p also when opening or starting the capture fails, not only when the console refuses the
  resource. Others report this failure for a console output smaller than the request, which ended the stream. A real smaller output
  is not tested here.

## 0.1.4 (2026-10-31)

### Added

- H.264 at 1440p and 4K on firmware 13.00, when the client asks for it. HEVC stays at 1080p. If the console refuses the larger
  capture, which two titles did, the stream runs at 1080p instead of failing, also when such a title starts during a stream.
  Measured on the home screen, in quiet game scenes and with noise in the console's browser; not yet during active play at 4K.

### Fixed

- HEVC no longer pauses after each key frame. The encoder skipped frames to make up for it: one per second at 15 Mbit/s,
  100 ms per second at 5 Mbit/s. Key frames now come every 10 seconds instead of every second, for both codecs, and clients
  still get one right away after packet loss.
- Opening the capture is repeated for about a second when the service doesn't list the host's resource as active, seen on
  firmware 10.40. If it keeps failing, the diagnostic report lists the active resources. Whether this helps on 10.40 is not known.
- A stream no longer fails when the capture resource is still listed right after the last session closed it.
- Docs: the host does give paired clients the console's MAC address. Whether Wake-on-LAN wakes the console is untested.

## 0.1.3 (2026-10-31)

### Added

- Diagnostics page in the app: a report for bug reports, without addresses, device names or ids. Read it on the console,
  open it from a phone or PC at `http://<console-ip>:47996` while the page is open and the host runs, or fetch
  `/data/prosperosunshine/diagnostics.txt`.
- The home page says when the firmware is untested, and why capture failed: HDR on, capture in use, firmware not
  supported, or the step that failed.
- The host writes its steps to `/data/prosperosunshine/host_diag.log`, which survives a crash.
- Adaptive triggers: effects a game sends reach a DualSense on Moonlight for PC. Other clients ignore them. If a stream
  ends during an effect, the trigger stays stiff until the next connection, because Moonlight doesn't reset it.

### Changed

- After rest mode the host starts its services again by itself instead of staying unreachable. This worked in two tests on
  the home screen, with no game open and no stream running. An earlier test without this ended in a hung console, for
  an unknown reason, so to be safe, turn the console off instead.

### Fixed

- "Start at boot" failed with "Cannot read the Payload Manager's autoload.txt" once the Payload Manager had saved that
  file itself, for root only. The host now makes the change when the app may not, so the host has to run for it.

## 0.1.2 (2026-10-31)

### Added

- Rumble: classic two-motor vibration from the console reaches the Moonlight client, including short pulses.
- Light bar: the colour a title sets on the controller reaches the Moonlight client.
- HEVC (8-bit, firmware 13.00): clients that support it can stream HEVC. `hevc_mode = 1` in `sunshine.conf` turns it off.

### Changed

- Bitrate cap raised from 15 to 50 Mbit/s, for H.264 too. The encoder now opens at the client's bitrate instead of being
  raised afterwards, which is what stopped it above 15 Mbit/s.

## 0.1.1 (2026-10-31)

### Added

- PS button for clients without one, such as Moonlight's on-screen controller: hold Select for half a second. A short
  press sends Create on release. `back_button_timeout` in `sunshine.conf` sets the time; -1 turns it off.

### Fixed

- README: a second ELF does not restart the host, it exits and the old host keeps running.

## 0.1.0 (2026-10-30)

First release. Tested on PS5 firmware 13.00; other versions are untested.

### Added

- Sunshine-compatible host as an ELF payload: pairing, 1080p H.264 video from the console's encoder, game audio, and
  a virtual DualSense per Moonlight gamepad.
- The stream follows the client's frame rate (30 or 60 fps) and bitrate (up to 15 Mbit/s). Other resolutions are
  delivered as 1080p; Moonlight scales them.
- The console announces itself over mDNS, so Moonlight lists it without entering an address (confirmed on iPhone).
- Control socket for status and PIN entry, bound to the console itself by default.
- PS5 app `PPSA47989` for starting and stopping the host, autoload, settings and PIN entry.

### Known limits

- H.264 SDR 4:2:0 only: no HEVC, AV1 or HDR.
- One stream at a time.
- Rest mode is untested.
