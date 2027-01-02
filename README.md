# ProsperoSunshine

![ProsperoSunshine](docs/images/banner.jpg)

A native, Sunshine-compatible game-stream host for the PlayStation 5. Add your console to Moonlight and stream
the PS5 screen, game audio and controller input over your LAN.

> **Stable [1.0.0](https://github.com/Darkatek7/ProsperoSunshine/releases/tag/v1.0.0)** · [Changes](CHANGELOG.md)
> Pairing, H.264, HEVC and HDR from 360p up to 4K at 30 or 60 fps, game audio, controller, keyboard and mouse input work end to end
> with Moonlight on PC, in the browser (Moonlight Web) and on iPhone. For measured results and remaining issues on firmware 13.00, see [test notes](STATUS.md). Firmware 10.20 was tested by a contributor at 1080p. Users report streams on
> 7.00, 8.60, 9.60, 10.40, 11.20, 11.40, 12.20, 12.40, 12.70, 13.40, 13.42, 13.60, 14.00, 14.10, 14.23, 14.40 and 14.42, not measured here ([what is verified](#what-is-verified)). A second device can join a running stream as another player, in its own codec, dynamic range or resolution up to 1080p. Not every client or game has
> been tried.

## How it works

ProsperoSunshine builds [Sunshine](https://github.com/LizardByte/Sunshine) (pinned commit, small documented
patches) for the console and replaces the parts that talk to PC hardware:

- **Video:** the console's hardware encoder (Avcap2) delivers H.264 or HEVC, 8 bit or HDR, straight into Sunshine's packetiser.
- **Audio:** game audio as PCM from the same capture service, encoded by Sunshine's Opus path. Stereo, or 5.1 and 7.1 with
  the experimental Surround switch.
- **Input:** a native virtual DualSense per Moonlight gamepad, with touchpad and motion sensors, and a virtual keyboard and
  mouse for Moonlight's keyboard and mouse. A device without a controller plays with its keyboard and mouse as a
  controller of its own.
- **App list:** "PS5 Screen" and the console's installed games, with their covers. Sunshine's web UI is replaced by the PS5
  app and a small [web page](#web-page) of the host's own, which is off until you set a login.

Details: `docs/adr/001-sunshine-port.md`. Roadmap: `ROADMAP.md`; verified state: `STATUS.md`;
reverse-engineering notes: `docs/` (German).

## Requirements

- PS5 firmware: **13.00 and 10.20 are tested** (10.20 from 360p to 1080p, where the encoder takes no bitrate; its picture quality
  follows the bitrate set in Moonlight instead, and it sends well below it). Other versions are
  untested here; [What is verified](#what-is-verified) lists what users report from them. The host refuses a version
  only if its system-library lookups fail (`docs/firmware-porting.md`, German). Firmware
  9.60 has its own capture record, measured by a contributor. A title's sandbox has no `/data` there, so the app reaches its
  files through the running host (start the host before saving settings); not tried on such a console yet.
- A homebrew environment with an **ELF loader** (for example one listening on port 9021). The app also needs
  [ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus), which registers titles from `/data/homebrew/`.
- No PS VR session while streaming.
- **PS4:** not supported by this host. [thejswaggart's fork](https://github.com/thejswaggart/ProsperoSunshine) is a
  separate, experimental PS4 port with its own releases and issues. It patches the PS4's kernel and isn't tested or
  supported here, so please report PS4 problems there.
- A wired or good wireless LAN, and a Moonlight client in the same network.

## What is verified

Three kinds of evidence, kept apart: **measured here** (on the project's console, with the numbers in `STATUS.md`),
**measured by a contributor** (their console, with logs or numbers) and **user report** (someone says it works or fails;
"with diagnostics" means the app's report came along). Only the first two count as verified, and a report doesn't become
more by being a good one. Per function and with the sources: [`docs/firmware-matrix.md`](docs/firmware-matrix.md) (German).

| Firmware | Evidence | What is known |
| --- | --- | --- |
| 13.00 | measured here | Every release: H.264, HEVC and HDR from 360p to 4K, sound, controller, keyboard and mouse, several players |
| 10.20 (PS5 Pro) | measured by a contributor | H.264, HEVC, HDR, 360p to 1080p, controller, profiles; 1440p and 4K with the experimental switch. H.264 needs software decoding on Windows (below). Open: the console's capture can get stuck until it restarts (issue 56) |
| 9.60 | measured by a contributor | Capture record measured with the firmware probe; H.264 and HEVC streamed from the contributor's fork, the release as it is isn't reported |
| 10.40 | contributor's probe, user reports with diagnostics | All modes open in the probe; HEVC streams; H.264 as on 10.20 |
| 8.60 | user report with diagnostics | H.264 at 1080p streams (software decoding on Windows); HEVC failed at its first frame |
| 11.20 | user reports with logs | H.264 at 1080p and 720p, also over Tailscale. One user's host didn't start, without a log (issue 51) |
| 11.40 | user reports with diagnostics | H.264 and HEVC at 1080p60, 1440p at a 4K TV |
| 12.20 | user report with diagnostics | HEVC at 1080p60 with sound; by the user's word also from a mobile network (issue 64) |
| 12.40 | user reports with diagnostics | HEVC and HDR up to 4K60 |
| 12.70 | user report with diagnostics | HEVC at 1080p |
| 13.40 | user report with a log | H.264 at 1080p |
| 13.42 | user report with a log (issue 87) | Host 0.9.4 streams H.264 at 1080p60 with sound. One capture loss after about 49 s, reopened in 1.9 s. The app failed with CE-105773-3 while it asked for 1 GiB of flexible memory; with 512 MiB (1.0.0-rc.3) it starts |
| 13.60 | user reports with diagnostics | H.264, HEVC and HDR up to 4K at a 4K TV; sound is stereo |
| 4.03 | [contributor tests](https://github.com/Darkatek7/ProsperoSunshine/pull/85), tested with 1.0.0-rc.2 by a contributor ([issue 75](https://github.com/Darkatek7/ProsperoSunshine/issues/75)) | H.264 at 1080p60 with game audio and virtual controller: ten streams without a missing frame. 1440p requests end as 1080p60, and so do 4K ones without the experimental switch; with it a user's log shows 4K60 for over 7 minutes without a missing frame ([issue 100](https://github.com/Darkatek7/ProsperoSunshine/issues/100)), after 1.0.0. The 150 Mbit/s and below-1080p switches work. HEVC and HDR aren't offered. Not measured here. |
| 7.00 | user report with a diagnostics report ([issue 106](https://github.com/Darkatek7/ProsperoSunshine/issues/106)) | 1.0.0: H.264 at 1080p60 with game audio and controller, four streams without a missing frame. The host can't read the console's list of controllers there, so a profile signed in on the console always says "Spectator only" and Take over has no effect: turn the DualSense off and use the plain "PS5 Screen" |
| 4.00, 8.40 | user reports with logs | Earlier releases failed to open capture. The new 4.x path still needs a 4.00 test. |
| 14.00 | user reports with a probe report ([issue 98](https://github.com/Darkatek7/ProsperoSunshine/issues/98)) | Test build `1.0.0-rc.3-fw1423-1` on a PS5 and a PS5 Pro: H.264 at 1080p60, and HEVC with the experimental switch for over 2 minutes, no missing frames. Releases up to 1.0.0-rc.5 pair but show no picture; fixed after it |
| 14.10 | user report with a log ([issue 101](https://github.com/Darkatek7/ProsperoSunshine/issues/101)) | The same test build: H.264, and HEVC with the experimental switch, at 1080p60 over a day, one stream 56 minutes. A second capture channel broke the capture, so it is off on 14.x. On a PS5 Pro with 1.0.0 and the switches, HEVC and HDR streamed, 1440p with a 4K title in front and 120 Hz Output off; the home screen stayed at 1080p there ([issue 105](https://github.com/Darkatek7/ProsperoSunshine/issues/105)) |
| 14.23 (PS5 Pro) | user report with numbers ([issue 95](https://github.com/Darkatek7/ProsperoSunshine/issues/95)) | Test build for 1.0.0-rc.4: H.264 at 1080p60; with the experimental switches HEVC and HDR up to 4K60, 150 Mbit/s asked for, no missing frames in 115 s. 1.0.0-rc.3 and older don't start there |
| 14.42 | user report ([issue 98](https://github.com/Darkatek7/ProsperoSunshine/issues/98)) | A build after 1.0.0-rc.5: H.264 at 1080p60 with game audio (diagnostics report); HEVC at 1080p60 as well, by the user's account. A 1440p request ended as 1080p60 on a 1080p TV. Another user's logs show HEVC HDR at 1440p60 with the experimental switches, no missing frames ([issue 104](https://github.com/Darkatek7/ProsperoSunshine/issues/104)) |
| 14.40 (PS5 Pro) | user report with numbers ([issue 95](https://github.com/Darkatek7/ProsperoSunshine/issues/95)) | 1.0.0: H.264 at 1080p60 in a game, 0 % frames dropped. HEVC, HDR and sizes above 1080p not tried. Needs 1.0.0-rc.5 or newer |
| 14.20, 14.22 | none | No report. They need 1.0.0-rc.4 or newer |

| Client | Evidence | What is known |
| --- | --- | --- |
| Moonlight for PC (Windows) | measured here and by a contributor | H.264, HEVC, HDR, keyboard and mouse, rumble with an Xbox controller. H.264 from firmware below 11 only with software decoding |
| Moonlight for Linux 6.2.0 | measured here (software decoding, virtual controller) and by a contributor | H.264, HEVC, two devices at once, rumble, the console menus |
| Moonlight for iOS (iPhone) | measured here and by a contributor | Up to 4K60, on-screen and Bluetooth controller |
| Moonlight for Android | measured here (Fire TV: 4K60 HEVC HDR) and by a contributor (phones) | H.264, HEVC, HDR. On one Google TV box HEVC stuttered, a known problem of that client's decoder (issue 61) |
| Moonlight Web (browser) | measured here | H.264 at 1080p; HEVC and input not tried |
| Artemis (Android) | measured by a contributor, user report | HEVC with sound and a DualSense, adaptive triggers |
| Moonlight on a Nintendo Switch, on a PS Vita | measured by a contributor | 720p HEVC on the Switch, 540p H.264 on the Vita |
| Moonlight for macOS | user report ([issue 98](https://github.com/Darkatek7/ProsperoSunshine/issues/98)) | H.264 and HEVC at 1080p60; controller and sound not mentioned |
| Steam Deck, Shield, Apple TV | none | No report |

Not supported: rest mode (see [Known limits](#known-limits)) and the PS4. Experimental, and so outside of what is promised
here: [IPv6](#over-ipv6-experimental), the error correction's own value for the internet and going on after a lost frame
without a keyframe ([Playing over the internet](#playing-over-the-internet)), and whatever sits under **Experimental** in
the app on a firmware where it isn't verified.

## Install

**Option A: the PS5 app "ProsperoSunshine" (`PPSA47989`).** The app carries the host and offers start/stop,
autoload through the Payload Manager, settings and PIN entry. Install it from ProsperoStore, or copy the folder from
`PPSA47989.zip` (GitHub release) to `/data/homebrew/`. Details: `app/README.md`.

| Home | Settings |
| --- | --- |
| ![Host status, start and stop, pairing](docs/images/app-home.jpg) | ![Host settings](docs/images/app-settings.jpg) |

**Option B: send the ELF manually.** Send `prospero_sunshine.elf` (from a release, or `out/` after building) to your
ELF loader. The host keeps its state (identity, paired clients, `sunshine.conf`) in `/data/prosperosunshine/`.
To replace a running host, stop it first (app: "Stop host"); a second ELF cannot bind the ports and exits, and the
old host keeps running.

**PS5 Payload Manager source (from 0.9.1).** Add this custom repository in [Payload Manager](https://github.com/itsPLK/ps5-payload-manager/blob/main/CUSTOM_REPOSITORIES.md).

```text
https://github.com/Darkatek7/ProsperoSunshine/releases/latest/download/payloads.json
```

This installs the standalone host. The catalog pins its download and SHA-256 to a specific release.
Keep only one autoload entry. If you already use the app to manage the host, update through the app to keep its
bundled copy in sync.

### Data on an M.2 or USB drive

A console reset can wipe `/data`, and with it the host's identity and every pairing. The host's data can live on the M.2
SSD or a USB drive instead, which may survive the reset
([issue 89](https://github.com/Darkatek7/ProsperoSunshine/issues/89)). In the app, open **Settings → Data location**:

- **Move to …** copies the data to `prosperosunshine` on that drive. The host reads each copied file back and
  compares it with the original, switches over, removes the console's copy and restarts. A folder that already holds other
  files is not used.
- **Use the data on …** switches to a folder that already holds the host's data. Use it after a reset or a new install of
  the app. The app asks before it switches, and the folder is used as it is: nothing in it is overwritten. Data still on the
  console stays there unused.
- **Move back to the console** copies the data back to `/data/prosperosunshine` the same way. Data left there by an
  earlier switch is moved to `earlier_data.<n>` there first, not overwritten.

**The folder holds the host's private keys.** Anyone with a copy can pose as this host to your Moonlight devices. Keep the
drive with the console, and don't share the folder.

The one-line file `/data/prosperosunshine/data_location` names the folder, for the host and the app. This includes a host
started at boot by the Payload Manager. The folder holds the identity and pairings (`sunshine_state.json`,
`credentials/`), `sunshine.conf`, `apps.json`, the web page's login and certificate, and the per-device and per-title
settings (`device_*.txt`, `keyboard_profiles.txt`, `menu_profiles.txt`, `hidden_apps.txt`, `button_remap.txt`,
`web_trusted.txt`, `web_risk_ack.txt`, `stream_history.txt`). Some files stay in `/data/prosperosunshine`: those that must
work without the drive, and those that belong to this console. These are the host ELF the app, the ELF loader and the
autoload start, the logs and the diagnostic report, `control_lan`, `haptic_blocked` and the other crash markers, and
`upnp_permanent.txt`.

If the drive isn't there when the host starts, the host waits for it. Meanwhile only the control socket answers, so the app
shows the warning and offers the choices above. After two minutes the host writes a warning to `host_diag.log`, but it
keeps waiting, and it starts as soon as the drive is there. It never starts with a new identity on its own: that would
make your devices pair again. To give up on the drive, choose **Use the console's folder** in the app. Without data there,
the host then makes a new identity.

The data must be in a folder directly on the drive: `/mnt/ext1` (M.2 SSD), `/mnt/ext0` (USB extended storage) or
`/mnt/usb0` to `/mnt/usb7`. The host takes a drive as there only when the folder holds its data: a drive that isn't
mounted can leave an empty folder at the same place. This was tested on a PC only, not yet on a console.

## Pairing

1. In Moonlight, pick the console, or add it by its IP address (`<console-ip>`), and start pairing. Moonlight shows a PIN.
2. Enter the PIN in the ProsperoSunshine app on the PS5 (option A). The app then asks for a name for the device, because Moonlight
   sends the same one, `roth`, from every device. Press Options to keep the suggested name.
3. Without the app (it doesn't start on your firmware, or you don't use it), approve it through the control socket
   ([Development control socket](#development-control-socket)). It listens on the console only; to reach it from your PC:
   1. Create the empty file `/data/prosperosunshine/control_lan` over FTP.
   2. Restart the host (send it to the ELF loader again, or restart the console).
   3. Send the PIN from the PC, on Linux or macOS:
      `printf 'PIN 1234\n' | nc <console-ip> 47995`

      On Windows in PowerShell:

      ```powershell
      $c = New-Object Net.Sockets.TcpClient('<console-ip>', 47995); $s = $c.GetStream()
      $w = New-Object IO.StreamWriter($s); $w.Write("PIN 1234`n"); $w.Flush()
      (New-Object IO.StreamReader($s)).ReadLine(); $c.Close()
      ```

   The same way, `WEBLOGIN SET <user> <password>` sets the web page's login; the page then starts at
   `https://<console-ip>:47990`.

   **Warning:** while `control_lan` exists, anyone in your LAN can pair a device, change the web login and stop the host.
   Delete the file when you are done and restart the host.

On the web page, **Go to pairing** takes you to the four-digit PIN field. **Copy host address** uses
the hostname you opened in the browser and the streaming port. If several requests are waiting, pick the
device by name and address. Changing the selected request clears the PIN.

Pairing survives host restarts. To rename a device or take its access away, select **Paired devices** on the app's home page. The
list also shows the mode each device last asked for. Removing a device ends its running stream, and it has to pair again to come back.

While someone streams, the app's home page shows **Streaming now**: each device with its name, address, codec and HDR,
resolution and frame rate, bitrate, how long it has been streaming and how many controllers it has. Its list also shows
what really reaches each device: the bitrate it gets, the round-trip time, and how often it lost a picture and asked for a
new one, which points to a weak connection. Select a device to end its stream; the game and the other devices' streams go
on, and the device stays paired and can connect again.

## Streaming

Start **"PS5 Screen"** in Moonlight to stream what the console shows, or pick a game to start it as well. Next to them,
Moonlight lists a "PS5 Screen" per console profile, with its picture and name: start one to play as that profile
([Profiles per device](#profiles-per-device)). The console's own question, "Who's using this controller?", doesn't come
up in a stream: whoever answered it could pick a profile someone is playing as, and the console then takes it from them.

Moonlight shows an app as running only on the device that streams it, and a game left running after its stream (below)
only on the device that started it. On every other device nothing runs: pick the game another device streams, or "PS5
Screen", to join that stream as another player, as Resume did before (on iOS and Android a plain tap now, no "Resume App"),
or a profile's "PS5 Screen" to join it as that profile. Moonlight asks to quit nothing first. Picking another game while one
runs is refused, and Moonlight says which one runs and to pick that one to join. On the device that left a game running,
picking a profile's "PS5 Screen" asks to quit the game first, and with **Quit closes game** on, that closes it: answer no
and resume the game instead; its controller then plays as from a game ([Profiles per device](#profiles-per-device)).

By default the host never closes a game, because that could lose unsaved progress. Quitting in Moonlight ends the stream, and
the game keeps running on the console. If another game is open, in front or behind the settings app, picking a game fails
and starts nothing: Moonlight says which title is open (error 409). Close it first, on the console or in a "PS5 Screen"
stream, then pick the game again. Media apps aren't listed; start those through "PS5 Screen".

**Closing the game from Moonlight:** with **Quit closes game** on in the app's **Settings**
(`close_game_on_quit = 1` in `sunshine.conf`, off by default), the host behaves like Sunshine on a PC for the game the stream
started, or the one already in front when you picked it. After the stream it stays listed as
running on that device while it is in front, so Moonlight there offers to resume or quit it, and picking another game asks
to quit it first. Other devices don't see it running: picking it joins it, and picking another game is refused while it is
open. While another device streams it, the device that started it doesn't see it running either, and picking it joins.
Quitting closes it as "Close Game" on the console does, and unsaved progress is lost. On Moonlight for PC, the stop button on
the running game quits it; so does Ctrl+Alt+Shift+E during the stream, which doesn't ask and also closes Moonlight, or any end
of the stream when "Quit app on host PC after ending stream" is on. With that option off (Moonlight's default),
Ctrl+Alt+Shift+Q only ends the stream and the game keeps running. On iOS the running game's menu has "Resume App" and "Quit
App", and another game "Quit Running App and Start"; on Android "Resume Session", "Quit Session" and "Quit Current Game and
Start", on the device that started the game. A device that joined the game closes it when it quits as the last one
streaming, if it is trusted with every app ([Hiding apps](#hiding-apps)); from its list it can't quit a game another device
left running, as it doesn't see it there. "PS5 Screen" closes nothing, and neither does a profile's "PS5 Screen": a Quit from a
device whose last stream started from one leaves the game running, also once that stream has ended (Moonlight then reports
that the game wasn't started by this PC; a second Quit closes it).

**PS button:** Moonlight's on-screen controller on a phone has none, so holding Select for half a second sends it. A
short press of Select sends Create when you let go, which means Create cannot be held. To get a plain Create button
back, set `back_button_timeout = -1` in `sunshine.conf`; a value of 0 or more is the hold time in milliseconds.

**Touchpad on a controller without one** (Xbox and most others): press **View and Menu together**, the buttons in the
places of Create and Options, for the touchpad click (the map or inventory in most games). Press View first or both at
once: Menu alone is Options at once. A DualSense or DualShock 4 on the client sends its own touchpad. Where a client passes
on an Xbox Series controller's Share button, that is the touchpad click too; Moonlight for Windows doesn't, as Windows
keeps it for the Game Bar.

**Several controllers on one device:** every controller on a Moonlight client is a player of its own. From a profile's
"PS5 Screen" the first one plays as that profile. From a game or the plain "PS5 Screen" it plays as the first of the
device's own profiles that is free, or, on a device without a list of its own, as the console's user if the device is
the host (below). Each further one joins as the next of the device's own profiles once it is first used. A device that
can choose freely, or isn't set yet, has none for it: that controller only watches, and the console says so (give a
device you play on with two controllers its profiles). A controller the client announces but never uses (Steam Input's
virtual one next to the real one, the on-screen controls) doesn't appear on the console at all. Two people on one PC need one
Moonlight with both controllers connected, not two clients. Measured here with the test client (two pads on one device),
and a contributor played with two controllers on one Moonlight client on 10.20.

**Passing the controller:** a friend whose stream only watches can take turns with the player whose controller the game
reads, on the same character, profile and saves, as when you hand someone the controller on the couch (an idea and design
of a contributor, issue 71). Any device whose stream only watches may ask, also one set to watch only, but not a second
controller of the player's own device. All by button position, on any controller:

- The friend holds **Up+Triangle** for 2 seconds to ask, while a game is in front. The console says who asks.
- The player holds **Up+Square** for 3 seconds to accept, or taps **Down+Square** to decline. Both still reach the game,
  so pause it first if they do something there. A hold or tap that began before the request doesn't count.
- The friend then plays the player's controller: the game sees the same controller, and rumble and trigger effects go to
  the friend (the rumble **Vibration** makes from the console's haptics goes with the host's controller, as without
  passing: the friend feels it when that is the controller passed). The player taps **Up+Square** any time to take it
  back; that tap never reaches the game. Whoever gets the controller has to let go of what they still hold then (a
  button, a trigger pressed, a stick pushed beyond a tenth of its way, a finger on the touchpad); until then nothing of theirs
  reaches the game.
- One request at a time, 90 seconds to answer, then it expires: an accept hold has to be complete within them, and an
  answer from the web page after them gets the expired request. Each device asks at most once every 90 seconds, counted
  from its request.
- The friend gets no PS or Create (whatever **PS for all players** says), can't switch profiles, and plays nothing while
  no game is in front. If the friend leaves, the player has the controller back at once; if the player leaves, the turn
  ends.
- While the friend's request waits or the turn runs, no controller of the friend's device joins the console with a
  profile of its own, also if one becomes free; they can again once the request or turn has ended.
- If another profile comes to the front (the console's user switches), the request or turn ends within a second: the
  game in front no longer reads that player's controller.
- During the turn the player's keyboard and mouse don't reach the game either, where they play as the player's profile;
  what they held at the handover is let go. The friend's own keyboard and mouse never act as the player's profile while
  the request waits or the turn runs.

The web page's Players tab shows a waiting request with **Accept** and **Decline**, and a passed controller with **Take
back**. When a controller at the console holds the game (a DualSense in the room), it can't be passed yet: the host
can't read its buttons, and it never takes a controller away from someone in the room for a friend. Only a device that may
play as that profile can take it from there, with **Take over** on (see "Taking a profile over from the
console" below). The same goes when a controller
at the console plays as the player's profile next to the player's stream controller: the game may read either, so the
request is refused with a notice and the friend may ask again at once. Someone in the room who turns a DualSense on and
picks the player's profile at the console's question takes the controller over, and the friend's turn ends (see "A
controller at the console"). Tried on 13.00 with Moonlight test clients and a DualSense at the console (`STATUS.md`).

**Only the host has PS and Create.** The host is the device whose controller came first while no other was connected; its
controller plays as the console's user. Every other player is a guest who can only play: their PS and Create presses are
ignored, also the "hold Select" PS, so a guest can't leave your game, open the control center, reach the console's settings
or broadcast your screen. The role belongs to the host's device, not to the first slot: when the host leaves, nobody else
gets it, and the host's device takes it back when it reconnects. Once every controller is gone, the next device to connect
is the host. To give PS and Create to everyone, turn on **PS for all players** in the app's Settings and restart the host.
On a device with [profiles of its own](#profiles-per-device), once you choose the [console menus](#console-menus), the
controller's profile decides instead of its role.

**Start timed against the refresh:** at 60 Hz output, a capture that starts less than about 4 ms before the console's
next refresh carries one frame (16.7 ms) more latency for the whole stream. The host learns the refresh timing from the
frames it reads and, when it has to, waits less than one refresh before it starts a capture. `start_phase = 0` in
`sunshine.conf` turns that off. Each start logs `capture start phase to_next_vsync=... waited=... grid=...` to
`host_diag.log`: how long before the next refresh it started, how long it waited, and whether the host could time it
(`aligned`) or not (`none`, `old`, `other mode`, `not 60 Hz`, `off`).

## Web page

The host can serve a small web page, so a phone or PC in your network can do what the app does without leaving the game:
see the host's status, version and firmware, enter the PIN of a pending pairing, end a device's stream, look at the last
streams that ended, rename or remove paired devices, choose the console profiles each device plays as and which of them reach the console's menus, let a device
follow the console's output size (a 4K stream goes on at 1080p when a game switches to 120 Hz, see
[Known limits](#known-limits)), [hide apps](#hiding-apps) from devices you don't trust, change the settings, read or download the end of `sunshine.log` and `host_diag.log`, get the same
diagnostic report as the app's (ready to paste into an issue), and restart the host.
It is off until you set a login, and nothing listens on its port before that.

1. In the app, open **Settings**, choose **Web page** and set a user name and a password (8 to 128 characters). The page
   starts right away. Turn it off there again; the login stays stored for the next time.
2. Open `https://<console-ip>:47990` in a browser (the **Base port** plus one, if you changed it). The page has its own
   self-signed certificate (made on the console, renewed by the host), so the browser warns once; accept it for this
   address. On an iPhone in Safari that takes a few taps: **Show Details**, **visit this website**, then **Visit Website**.
3. Sign in. A session ends after 12 hours without use, or when the login changes. With **Remember me on this device**
   (off unless you tick it) the browser stays signed in for 30 days from that sign-in, also across host restarts and a
   closed tab. The host keeps only a SHA-256 hash of such a session's token, in `/data/prosperosunshine/web_remembered`.
   Changing or forgetting the login in the app, turning the page off, and **Sign out** on the page end every remembered
   session, so signing out on one device also signs out a lost phone.

- The page answers only the LAN and Tailscale addresses (100.64.0.0/10); every other address gets 403. **Don't forward
  TCP 47990 to the internet.** Over [ps5-tailscale](#without-port-forwarding-tailscale) it is reachable only if 47990 is
  among the ports it passes. ps5-tailscale forwards its clients from the console itself, so the page sees all of them as
  127.0.0.1: they share one counter for failed sign-ins, and the log names 127.0.0.1 for each of them.
- After 5 failed sign-ins from one address, the page waits 30 seconds before the next try, doubling up to 15 minutes; after
  20 from all addresses together, every address waits the same way until the next good sign-in. Failed sign-ins are
  logged with the address, never the password. The password is kept only as a salted PBKDF2-SHA256 hash in
  `/data/prosperosunshine/web_login`.
- **Players** shows who plays as which console profile right now. Each profile says whether it is signed in and in front,
  and which stream's controller plays as it, with how long that controller has gone without input. Each stream says
  which packet size the client requested, its mode, whether it plays or only watches and why, and its round trip
  with a small graph of the last five minutes, where the requests for a new picture are marked. Spectators are listed
  together with their resolution. Packet size alone cannot identify the network path.
  Where it was measured, an app took input from only one of two controllers of the same profile: while a stream's
  controller plays as your profile, also on a stream you forgot on another device, a game may ignore your own controller
  at the console. **Release controller** takes that controller off the console while the stream goes on, and it comes
  back at its next new button press; **End stream** ends the stream. The host can't see the controllers at the console itself: a profile
  without a stream's controller shows as signed in at the console, whether or not a controller is on there.
- **Recent streams** on the page's first tab lists the last 20 streams that ended: the device, when it ended and how long
  it ran, the codec and mode, the bitrate asked for and the video sent on average (error correction included), the round
  trip (last sample and highest sample), capture interruptions and requests for a new picture. The host samples
  once a second, so it may miss a final interruption at disconnect. Game switches can interrupt capture.
  Moonlight can request a new picture when starting up. Only the client knows how many frames it dropped.
  The list is kept in
  `/data/prosperosunshine/stream_history.txt` and outlasts a host restart, and `sunshine.log` gets a `Stream ended:` line
  with the same numbers, without the device.
- **Stream report** under Recent streams downloads a text file from your browser. Select the network path,
  TV state and console output you used. If Moonlight gives a dropped frame count, enter it here. A question mark
  means unknown. The file omits names, addresses, device IDs and dates. The version and firmware describe the
  current host, so collect the report before upgrading. [Comparing two runs](docs/stream-report.md).
- Settings changed on the page apply when the host starts again, except **Take over** and the vibration
  and trigger settings under Controller, which apply within seconds. After **Save** the page offers to restart it, and until
  then a banner says the saved settings aren't applied yet. The Experimental switches stay in the app, where they are
  checked against the firmware.

### Find a streaming problem

The web page follows the browser language. Choose English, Deutsch or 简体中文 in the header to override it
on this browser. Auto returns to the browser preference. Some messages still appear in English.
The console app and its notifications have separate language support.

**Overview** shows each stream's negotiated video mode, send rate, round trip and recent connection history.
A still scene can use very little bandwidth. Check Moonlight's own statistics for decoded frames and packet loss.
The **Diagnostic report** button downloads the masked report. Review the file before posting it.

Open **Test controller** while playing and hold L2 and R2 one at a time. Each bar shows the last value sent to
the virtual controller (0 to 255) and the highest sample seen since opening the tester. Check whether the matching
button also lights up. The stick coordinates run from 0 to 255 with centre near 128. Brief taps can fall between
samples. **The game still receives every input.** Closing the tester, switching tabs or hiding the page stops
sampling. Anyone signed in to the host page can see these readings for all active virtual controllers.

To swap gameplay buttons in one game, see [Button swaps per game](docs/controller-remap.md).
For example, `PPSA01234 cross=circle` in `/data/prosperosunshine/button_remap.txt` swaps Cross and Circle
for that title. Replace the example ID with the game's own. The PS button and Create stay under the profile rules.

## Profiles per device

Each paired device can be given the console profiles it plays as. Lend the console to a friend and they play on their own
profile, with their own saves, and nobody at their place can load, overwrite or delete yours. The [web page](#web-page) asks
right after pairing, and **Devices** changes it later; the app only says that it is set there.

- **Only these profiles:** Moonlight shows a "PS5 Screen" for each of the device's profiles, in place of the one
  without a profile, next to the games. The stream's first controller plays as the one picked; in a game started from
  the list, and for every further controller, each joins as the next of its profiles that is free. The console doesn't
  ask "Who's using this controller?". The host signs the profile in if needed, and the console shows "<profile> joined
  the party". A profile isn't free while another controller of the host plays as it, of any device, or while a
  controller at the console is on it (see "A controller at the console" below). Its "PS5 Screen" then carries a red
  **Spectator only** badge, and a stream started from it only watches: the console says so, and the player leaves the
  stream and picks another profile, or, for a controller at the console, turns that one off and presses a button. A
  controller beyond the device's profiles doesn't join, and the console says why. Should none of its profiles be on the
  console any more, the device gets the plain "PS5 Screen" back.
  - With a controller, the device's keyboard and mouse are its own, in the profile that controller plays as: they type
    into text fields as that profile, and the console doesn't ask who uses them.
  - Without one, they play as a controller of their own ([Keyboard and mouse as a controller](#keyboard-and-mouse-as-a-controller)).
  - They never reach the console's shared keyboard and mouse, which belong to no profile: the console would ask "Who's
    using this mouse?" and let anyone pick.
- **Watching only:** with none ticked, Devices marks the device **Spectator**. It streams but doesn't play: the console
  shows "<device> joined as a spectator", and its controllers, keyboard and mouse don't join. Give it a profile while it
  streams and the console tells it at once; its next press joins as it, without reconnecting.
- **Can choose freely** (marked Risky): any profile can be picked, yours too. Moonlight's list keeps the games and the
  plain "PS5 Screen", and adds a "PS5 Screen" per profile of the console, so such a device sees every profile's name and
  picture, and which are in use, before it streams. From a profile's "PS5 Screen" it plays as that profile, the same way
  as above, and a profile in use carries **Spectator only**. From a game or the plain "PS5 Screen" its first controller
  plays as the console's user, as before, when the device is the host ([Only the host has PS and Create](#streaming)).
  The console's user is the one profile signed in on the console; with none signed in, the console's first profile,
  which the host signs in. While more than one is signed in (the console asked then), it isn't clear which, and the
  controller only watches: pick that profile's "PS5 Screen". While a controller at the console is on the console's user,
  the stream's controller only watches too (see "A controller at the console" below). A profile another device played as
  stays that device's until the host signs it out (45 seconds after it left), and isn't anyone else's console's user
  meanwhile. Nobody gets the console's question: a further controller of such a device, and one of another such device
  while the console's user is taken, only watch, and the console tells the player to pick a profile's "PS5 Screen" in
  Moonlight or to have the device given its profiles on the web page. There is no profile to switch to: to play as
  another, leave the stream and pick it. Choosing this asks whether you trust the device, and saving it marks the device
  **Trusted**; a no goes back to **Only these profiles** with what was ticked. Devices paired before profiles, and those
  not set yet, work like this too. Overview warns about the ones you haven't trusted; **Don't show again** stops it for
  those devices, and Devices still marks them Risky. Tap a device's badge in **Devices** for why it is risky and **I
  trust this device**: it then shows **Trusted**, the notice leaves it out, and its badge has **Stop trusting**.

**A controller at the console:** a profile with a controller at the console on it (a controller the console lists as
one, such as a DualSense in the room or the test tools' controller; measured with a virtual controller standing in for a
DualSense on 13.00) is in use for every device: its "PS5 Screen" says **Spectator only**, and a stream's controller that
would play as it only watches, from its card, from a device's list, or as the console's user from a game or the plain
"PS5 Screen". The console names the profile and says what to do: turn that controller off and press a button, and the
stream's controller joins as the profile without restarting the stream; or pick another profile's "PS5 Screen". The
device's keyboard and mouse wait the same way; once they are on the console they stay for the rest of the stream, unless
another device's controller joins that profile. Anything else at the console on a profile (a device the console lists
with another kind than a controller, which another kind of controller may be) keeps the rule from before the list for
that profile (below).

**Taking a profile over from the console** (off by default): a player who left their DualSense on downstairs can play
their own profile from upstairs. With **Take over** on (Controller in the app's or the web page's Settings,
`take_over_at_console = 1` in `sunshine.conf`; read within seconds, also during a stream), the console's notice about that
controller says how: hold **Up+Triangle** for 2 seconds on the stream's controller. The host then puts the stream's
controller on the profile and turns the controller at the console off; the game reads the stream's controller from its
next press, and the console says who took which profile over. Only a device that may play as that profile can (its card,
its list of profiles, or as the console's user, by the rules above), and only when nothing but the controller at the
console keeps it out: never a profile another stream's controller plays as, nor from a card one the host holds for
another device. It has no effect where the host can't read the console's list of controllers (seen on 4.03 and 7.00).
A device that can choose freely (**Risky** in **Devices**), or whose profiles aren't set yet, may play
as any profile, so it can turn off anyone's controller at the console; give it only its own profiles before turning
this on.
- The same hold asks another player for their controller (passing the controller, above) wherever a stream only watches
  for another reason. Where a hold would take a profile over, the console's notice names only that.
- A controller the console's call doesn't turn off stays on the profile, as the test tools' virtual controller did on
  13.00. The host looks at the console's list of controllers from two seconds after the call on; if one it turned off is
  still on the profile five seconds after it (or the list can't tell by then), it takes the stream's controller off again,
  the console says so, and the stream only watches. So does a call the console refuses. The device may try again 20
  seconds later; a hold before that is told how long.
- The device's keyboard and mouse follow its controller, as always. A friend's turn with a stream's controller on that
  profile ends as it does when someone at the console takes the profile (below).
- Taking it back at the console works as before: turning the DualSense on brings up "Who's using this controller?", and
  picking the profile there gives it to the DualSense; the host takes the stream's controller off (below).
- The call that turns the controller off was measured on 13.00: a DualSense turned off, and the game read the stream's
  controller from its next press. On 13.00 the whole take-over worked with a DualSense in Super Mario 64, and the tools'
  virtual controller was given back after five seconds as described; other firmware is untried. If the
  host stops during that call, it leaves `take_over_blocked` in `/data/prosperosunshine/` and takes no profile over from
  then on; delete that file to let it try again.

**Taking a profile over at the console:** turning a controller on at the console while a stream's controller plays as
its profile brings up the console's "Who's using this controller?" (also after the stream took the profile over from it,
above). Once that profile is picked there, the host takes
the stream's controller off within about two seconds, the console says so, and the game reads the controller at the
console. Until now the stream's controller stayed and the game read only that one (measured on 13.00 with a DualSense,
`STATUS.md`). The stream then only watches as above, and its next press after that controller is off plays as the
profile again; a device with a list of profiles joins its next free one instead. A friend's turn with that controller
ends. A profile the host signed in for the stream is that player's from then on, and the host doesn't sign it out.

A profile someone signed in at the console without a controller on it is free: its card plays, and so does a device's
list or the console's user. The host doesn't sign it in (it already is), and it never signs it out: after the stream the
profile, and the game it was in, are as before. One person with one profile can stream it from away that way.

The host reads this from the console's list of controllers and their profiles, leaving its own stream controllers out
(it knows which device plays on those), and its keyboards and mice too (not measured yet: should a controller's line say
`table unknown (other device type ...)` while only the host's own devices are on that profile, it is them, and the rule
from before applies to it). The list holds 16 devices, about half of them the console's own, so with several devices
streaming at once it can be full, and then the rule from before applies as well. Where that list can't be read,
everything goes as before:
a profile someone signed in on the console counts as in use for a card and a device's list, as a controller in the room
may play as it (sign it out there first), and the console's user is joined beside whoever is on it. `sunshine.log` says
so at the host's start (`controller_table=unsupported`, `retrying` or `down`, and again if that changes later), and a
controller's line says `table unknown (...)` with the reason when one read couldn't be gone by for its profile. The list
was read on 13.00 with a virtual controller standing in for a DualSense, and by a contributor on 10.20 on a PS5 Pro with
DualSense controllers.

A renamed profile gets a new "PS5 Screen" in Moonlight. After a new profile picture, Moonlight may keep showing the old one
until it fetches the app pictures anew.

**Switching profile:** a player on a device with more than one profile switches to its next free one with
**Ctrl+Backspace** on a keyboard, or by holding **L1+L2+R1+R2** for two seconds on a controller. The console shows "<old>
switched to <new>", and that controller starts there next time. Once it has gone round all of them, or after
a refused switch, it waits 20 seconds before it can switch again, so nobody fills the screen with notifications.

**Changing a device's profiles while it streams:** the stream goes on. Profiles added are there at once, and the console
says so: a spectator joins with its next press, a player can switch to them. A controller playing as a profile taken away
leaves it, and the console says so: it only watches until a button joins it as another of the device's profiles, if one
is free.

**Signing in and out:** the console takes four signed-in users at most. With four, a controller whose profile can't be
signed in watches, and the console says why; a press tries again. The host signs out the profiles it signed in 45 seconds
after their last controller left, so a Moonlight client that reconnects finds the profile, and the game it was in, as they
were, and when it stops. It leaves signed in the profile in front on the console, one that a controller which got it from
the console's question plays as, and any while the console doesn't answer. A profile left signed in because it was in
front, most often because its player's game is still open, stays the device's: it can come back to it at any time, also
after the 45 seconds, until someone signs it out on the console.

**Guests:** the host can't add a Quick Play guest yet; the web page shows it greyed out. Until it can, create guest
profiles on the console, up to four ("Guest 1" to "Guest 4"), as the console takes four controllers at once, and give
them to the devices you lend. A device with all four can play with four controllers and reaches no one else's profile.
Unlike Quick Play, these profiles keep their saves, shared by everyone who plays on them; a friend who wants to keep their
own gets a profile of their own.

The setting lives in `/data/prosperosunshine/device_profiles.txt`. A device whose line there is damaged only watches, and
so does every device while the file can't be read: an error never gives a device a free choice.

### Console menus

**Devices → Console menus** chooses which profiles reach the console's own menus from Moonlight. Lend the console and a
friend plays their game, but can't open Settings, update the system (which also ends the jailbreak) or sign in to PSN.
On a device with profiles of its own:

- A controller playing as a chosen profile has PS and Create, also F1 and F2 of the
  [keyboard's controller](#keyboard-and-mouse-as-a-controller), Windows+Esc and the PS of a held Select. A controller
  playing as another profile has neither, even the host's. The device's own keyboard plays as the profile of its first
  controller, and for a profile without the menus its two keys into them do nothing: Print Screen (the Create menu) and
  Pause (the control center).
- Only a device with at least one chosen profile, or a [spectator](#profiles-per-device), gets **"PS5 Screen"** in its app
  list, and the host refuses to start it for any other device, as a client can ask for an app by its id without seeing it.
  A spectator only watches: it has no input to reach the menus with. Any device can start a game from its list,
  and leave it with Quit when **Quit closes game** is on.
- While no game is in front (the home screen, an app of the console's, a media app or homebrew), the
  controllers, keyboard and mouse of other profiles do nothing, and a press says why: "<profile> can't use the console's
  menus. Start a game from Moonlight". They play again once a game is back in front. A game left open behind the home
  screen doesn't count: PS held on a controller of a chosen profile opens the home screen, and the others wait until the
  game has the screen again. The control center that a short PS opens over a game leaves it in front.

Until you choose (the default), everything goes as before: the host's controller has PS and Create (every controller with
**PS for all players**), and every device gets "PS5 Screen". Choosing no profile closes the menus to all of them. Devices
that can choose freely keep the host's rule either way, as they may pick any profile, also one that reaches the menus.
A change counts within a second, also during a stream. Devices shows "(menus)" after a device's profiles that
reach them. The choice lives in `/data/prosperosunshine/menu_profiles.txt`; while it is there but can't be read, no profile
reaches the menus.

**Set a sign-in passcode on your own profile.** The console's own user switching stays outside the host: a controller
that reaches the console's menus can still reach it.

## Hiding apps

Some apps can change the console: a store installs, updates or removes games. The [web page](#web-page)'s **Apps** lists
the installed titles; **Hide** keeps one from devices you don't trust. Such a device doesn't see it in Moonlight, and the
host refuses to start or resume it, also when the device asks by an app ID it remembers from an older list (Moonlight
"Launch app failed: This app is hidden on this device"). **Apps** never hides **PS5 Screen**: whether a device gets it goes
by the [console menus](#console-menus). While a trusted device streams a hidden app, the others can't join it.

This only keeps the app out of Moonlight. A device streaming PS5 Screen with a controller can still open the app from the
console's home screen, like anyone holding a controller in the room; a spectator (see [Profiles per
device](#profiles-per-device)) can't, nor can a controller whose profile doesn't reach the [console menus](#console-menus).

Trusted with every app is a device you trusted in **Devices** (**I trust this device**) that still plays as any profile.
Limit its profiles or make it a spectator, and it counts as not trusted for apps too, while its mark stays. Nothing is
hidden until you hide something. The list lives in `/data/prosperosunshine/hidden_apps.txt`, one title ID a line; the
control socket has `APPS` and `SETAPPS <title id> <hidden|shown>`.

## Keyboard and mouse as a controller

A device without a controller plays with its keyboard and mouse: they become a controller of their own, a player like any
other. If you already play with keyboard and mouse on a PC, it should feel familiar: W A S D move, the mouse turns the
camera, the mouse buttons are the triggers, Esc pauses. The controller appears with the first key or mouse button that is
one of its buttons; moving the mouse or turning the wheel alone doesn't add it, so someone who only watches takes no player
slot. Like any controller, it plays as a profile of its device: the one picked in Moonlight, the next of the device's
own, or the console's user from a game or the plain "PS5 Screen" on a host device without a list of its own (see above).

| Keys (every profile) | Controller |
|---|---|
| Enter | ✕ |
| Backspace | ○ |
| Esc | Options (pause) |
| Tab | touchpad (the map or inventory in most games) |
| F1 / F2 | PS / Create, the host only (as on every controller, see above) |
| Windows+Esc | PS, as F1 |
| Windows+Shift+Esc | PS held (650 ms), for the screens that ask to hold PS |

**Moonlight for iPhone and iPad** has no PS button, and its on-screen keyboard has no F1. Touch the screen with three
fingers for the keyboard. For PS, tap Win, Esc and Win again; to hold PS, tap Win, Shift, Esc, Shift and Win: Win and
Shift stay down until they are tapped again. Both work on the keys of a device with a controller too (its on-screen
controller, say, or one connected by Bluetooth): they press that controller's PS, with the same rules for who may. When a
controller of Moonlight for iPhone or iPad joins that may press PS, the console says how, once per device.

The rest depends on the profile: **Keyboard profile** in the web page's Settings (`keyboard_mouse_profile` in
`sunshine.conf`, `standard` unless set). They follow the keyboard layouts of PC games of each kind;
[docs/keyboard-profiles.md](docs/keyboard-profiles.md) has every table and why. All of it is optional: without settings,
`standard` applies.

| Profile | For | What changes |
|---|---|---|
| `standard` | menus, most games | W A S D left stick, I J K L right stick, arrows D-pad, Space ✕, Q □, E △, Z / C L1 / R1, 1 / 3 L2 / R2, F / G L3 / R3, T touchpad; mouse: right stick, left button R2, right L2, middle R3, side buttons L1 / R1, wheel D-pad |
| `action` | third-person action, open worlds, souls-likes | Space ✕ (jump), Shift ○ (dodge, run), Q or R □, E △, Ctrl walks (half the stick); left mouse button R1, right L1, side buttons L2 / R2 |
| `shooter` | shooters (Call of Duty, Battlefield, Destiny 2, Apex, Far Cry, Cyberpunk) | Space ✕ (jump), Shift L3 (run), C or Ctrl ○ (crouch), E, F or R □ (interact, reload), V R3 (melee), Q L1, G R1; the wheel changes weapon (△) |
| `driving` | racing | W R2 (throttle), S L2 (brake), A / D steer, all three easing in over 0.2 s; Space ○ (handbrake), Shift △, E / Q ✕ / □ (gears), F L1 (look back), Ctrl halves throttle, brake and steering; the mouse doesn't steer |
| `fighting` | fighting games | W A S D and Space (up) on the D-pad, exact diagonals; U I O □ △ R1, J K L ✕ ○ R2, P L1, ; L2; no mouse |
| `platformer` | 2D platformers and metroidvanias | arrows move, Z ✕, X □, C R2, A ○, S L2, D △, E R1, Tab L1, I touchpad; no mouse |
| `sports` | football, basketball | W A S D left stick, I J K L or the numeric keypad right stick, Space ✕, F or Num 5 □, R △, E ○, Shift R2 (sprint), Ctrl L2, Q L1; no mouse |

**Vehicles:** in `standard`, `action` and `shooter`, Caps Lock switches a vehicle layer on and off, for games where you
walk and drive, and its light shows when it is on. Only W (throttle, R2), S (brake, L2), A and D (steering), Space
(handbrake, R1) and Ctrl (half throttle, brake and steering) change, easing in as in `driving`; every other key and the
mouse stay as on foot, so getting out, shooting from the car and the camera are where they were. The host can't see
whether you are in a car, so switch it yourself; if the light is the wrong way round, press Caps Lock twice. It suits GTA V
and the GTA Trilogy (Modern controls), Cyberpunk 2077, Far Cry 5 and 6, Watch Dogs, Days Gone, Death Stranding and Fortnite;
there the handbrake may sit on another button (○ in Far Cry 6 and Days Gone, L1 in Fortnite). Leave it off for horses
(Red Dead Redemption 2, Ghost of Tsushima, Horizon's mounts, Assassin's Creed): they ride like walking. Planes and
helicopters have no layer of their own yet.

A key gives full deflection, two keys on one stick a diagonal, and opposite keys cancel out, also on the D-pad. The mouse
turns the right stick faster the faster it moves and lets go shortly after it stops. **Ctrl+Alt and the wheel** set how
fast while you play, a step at a time (nothing shows on the console, which everyone sees); the host keeps it per device and
profile. Where Ctrl is a button (`shooter`, `sports`), press Alt before Ctrl, or Ctrl adds the controller like any button. It works in Moonlight's relative mouse mode (Ctrl+Alt+Shift+M), which games use.
Each wheel step is a short tap on the D-pad. Moonlight's own shortcuts (Ctrl+Alt+Shift and a key) stay Moonlight's.

**Menus:** the arrows, Enter, Backspace and Esc are the same in every profile. Hold **the key right of the space bar**
(right Alt or AltGr, the right ⌘ on a Mac) for the menu keys in any profile: `standard`'s, with W A S D on the D-pad,
which every menu takes; some, the console's own among them, ignore the stick. With no game running (none open, not even
suspended behind the home screen), the keys are the menu keys anyway.

**Typing:** the keyboard is a controller here, so it doesn't type into the console's text fields. Use the console's
on-screen keyboard (✕ on Enter picks a letter), connect a controller, or set `keyboard_mouse_pad = 0` to send the keys to the
console as before. A device's own keyboard and mouse then play as the profile its first controller would get, and they
don't count as using it: two devices that both play as the console's user type and point as that profile together, as
the console's shared keyboard and mouse did before.

**By game:** with **Keys by game** on (Controller in the web page's Settings, `keyboard_mouse_profile_by_game = 1`, off by
default) the running game picks the profile, from a map of about 3,000 PS4 and PS5 games made from Wikidata. In the web
page's **Apps** tab, **Keyboard and mouse** gives any installed game a profile of your choice, which counts either way
and for the game in front within a few seconds of the next key or mouse input. The choices go into
`keyboard_profiles.txt` next to `sunshine.conf`, your own list, which also takes any title ID (homebrew and forwarders,
such as your own Mario Kart 8 Deluxe forwarder set to `driving`) and profiles of your own with some keys changed; those
show up in the Apps tab too. See [docs/keyboard-profiles.md](docs/keyboard-profiles.md).

**When a controller connects** to that device, it takes the keyboard's place quietly: the same player, so the console
doesn't ask again. From then on the keyboard and mouse are the console's keyboard and mouse, as before. If that
controller drops (a flat battery, a loose cable), the console says so; the next key on the keyboard takes a controller
again. `keyboard_mouse_pad = 0` in `sunshine.conf` turns all of this off. The settings aren't in the app yet; the host
reads them when it starts.

## Playing over the internet

A friend in another house can join like a device on the LAN. A contributor played that way with two of four players over the
internet (forwarded ports, a phone on 4G and one on another Wi-Fi). It isn't tested here. There are three ways in: forwarded
ports, below, [UPnP](#forwarding-the-ports-by-upnp), where the host asks the router to forward them, or
[Tailscale on the console](#without-port-forwarding-tailscale), which also works where you can't forward ports.

1. **Pair the device at home first**, on the same network as the console, or pair over the internet once the ports are open;
   either way the PIN goes into the app on the console.
2. **Forward these ports** on your router to the console, or let the host do it by [UPnP](#forwarding-the-ports-by-upnp)
   (the defaults; they move with **Base port** in the app's Settings):
   TCP 47984, 47989 and 48010, UDP 47998, 47999 and 48000. Nothing else needs to be open. Don't forward the
   [web page](#web-page) (TCP 47990), which answers only the LAN and Tailscale, or the control socket (TCP 47995), which only
   listens on the console itself anyway.
3. In Moonlight, **add the host by your public address** (or a dynamic DNS name for it).
4. **Lower the bitrate** in Moonlight to what the upload of your connection carries. Every player gets a copy of the stream,
   so two friends over the internet need twice the upload.

Tips:

- A friend whose Moonlight asks for **another resolution up to 1080p** (720p, say) or another codec gets a capture channel of
  their own, with their own bitrate. Asking for the same mode as you shares your stream, at your bitrate.
- **Encryption over the internet** in the app's Settings is on ("Optional") by default, so a client outside your
  network gets an encrypted stream when it supports it.
- **Short freezes over a slow or relayed path** (mobile data, Tailscale): for a client over the internet the host sends
  large frames, such as a new picture, spread out instead of in one burst. Two lines in `sunshine.conf` change how, for
  every client over the internet (a client on the LAN isn't paced), read when the host starts:
  `internet_pace_percent` (200 by default, 125 to 800) is how fast the rest of a large frame goes, in percent of the
  stream's bitrate, and `internet_burst_kb` (16 by default, 2 to 64) is how much of a frame leaves at once. A path that
  still freezes may take lower values, such as 150 and 8; a value out of range keeps the default. The host's log names
  both at each stream's start (`PS5 video: stream over the internet, ...`).
- **A path that loses packets** (mobile data, a weak Wi-Fi far away): **Error correction** in the app's Settings has a
  value of its own for devices over the internet, **Internet** (`internet_fec_percentage` in `sunshine.conf`, 0 to 80;
  unset, they get the value **At home**, 20 %). It is the share of extra packets that rebuild lost ones, and it comes
  out of the bitrate the picture gets. Measured on 13.00 with H.264 at 10 Mbit/s and packets dropped at random: with
  20 % a stream that loses 3 % of its packets lost 8 of 1800 frames, at 5 % it lost 40 and at 10 % it lost 359; with
  40 % it lost 0, 4 and 32, and the picture got a fifth fewer bits. With 10 % it lost 36, 246 and 937. So leave it
  alone on a clean path, and try 40 where the picture breaks up; loss in bursts is helped less (at 10 % loss in runs
  of 8 packets, 40 % still lost a third of the frames, 20 % a little more). The host reads it when it starts. The
  numbers come from loss made on purpose, not from a real path, so take the Internet value as experimental.
- **Going on after a lost frame without a keyframe** (experimental, HEVC only): `reference_frame_invalidation = 1` in
  `sunshine.conf`. A frame that can't be rebuilt normally costs a keyframe, a large picture that a lossy path may lose
  again. With the line, a device whose decoder can do it tells the host which frames it lost, and the encoder goes on
  from a picture the device still has. Measured on 13.00 with 6 % of the packets dropped: 4 to 5 keyframes in 30 s
  instead of 17 to 21, and the longest gap in the picture 67 to 69 ms instead of 97 to 104 ms. It is off by default
  because only Moonlight for Linux with software decoding has been tried; if the picture breaks up or turns grey after a
  loss on your device, remove the line and please open an issue naming the device. H.264 streams are not changed.

### Forwarding the ports by UPnP

With **UPnP port forwarding** on (the app's or the web page's **Settings**, `upnp = 1` in `sunshine.conf`, off by default),
the host asks the router to forward the six ports above to the console when it starts, renews them every 2 minutes and
removes them when it stops, waiting at most 3 seconds for the router. Each mapping it adds is recorded, so what it can't
remove then (a crash, rest mode taking the network first) is renewed by the next start, or removed by it when that port
isn't mapped anymore or UPnP is off. Without that start, a mapping with a lease lapses within the hour.
UPnP has to be on in the router. The web page's **Status** shows the result: the router, its internet side, and each port
that couldn't be forwarded. When that internet side is a public address, Status also shows it as **Internet address**,
with **Copy**: that's the address a friend adds in Moonlight.

- **Only the six stream ports**, never the web page or the control socket.
- **Ports forwarded to another device stay as they are.** If a PC on your network runs Sunshine with UPnP on the default
  ports, the router already sends them there; the host says so instead of taking them away. Turn UPnP off on the PC, or
  give the console another **Base port**. A rule you made by hand for the console counts as forwarded and isn't touched.
  Even an identical description does not make a pre-existing rule the host's. Renewal and removal require a recorded
  creation and a fresh match of the destination, internal port and full description. Failed or ambiguous queries never
  renew or remove a rule; the host still asks to add the port, which the router refuses when it goes to another device,
  and only a successful add makes the mapping the host's. On routers that report an internal port of zero, the host
  cross-checks the complete mapping table and rechecks the exact description before managing a recorded rule; it never
  treats zero as a wildcard.
- **A port the router keeps for itself** is refused with 729 (ConflictWithOtherMechanisms), even with nothing mapped
  on it. Status shows it as failed: give the console another **Base port**.
- **A router that only takes permanent mappings** gets them without a lease: they stay on the router until the host
  removes them. The host must first save and sync a recovery record; if that fails, it refuses the permanent mapping.
  After a crash, the next start checks those records, including when UPnP is off. A replaced or uncertain rule is left
  alone and its record retained. A record from 0.6.x, which has no description, is adopted once when the router still
  forwards that exact port to that exact address under one of the host's own descriptions; otherwise it is kept as it is.
- **Behind two routers** (your own router behind the provider's), the host asks the router the console is attached to,
  and when the one in front answers UPnP from your network too, it forwards the same ports there to your router. If the
  one in front doesn't answer, the web page says its internet side is private: forward the ports on the router in front
  by hand, or use Tailscale. Behind the provider's NAT (carrier-grade NAT) there is nobody to ask: use Tailscale.
  If several outer routers are equally plausible, the host declines to pick one by discovery order.

### Without port forwarding: Tailscale

Behind a double NAT, carrier-grade NAT or a router you can't change, forwarded ports don't help. [ps5-tailscale](https://github.com/holdmysocks/ps5-tailscale)
puts the console itself on your [Tailscale](https://tailscale.com) network as a payload, and from version 0.7.3 on it passes
ProsperoSunshine's ports by default. Nothing is open to the internet, only to the devices in your tailnet.

1. Install ps5-tailscale on the console as its README says, and log the console in to your tailnet.
2. Install Tailscale on the device you stream to, logged in to the same tailnet (or shared with it, for a friend).
3. In Moonlight, add the console by its **tailnet address** (the 100.x address or its name), pair, and stream.

If you set up ps5-tailscale before 0.7.3, its saved config keeps the old UDP list: add `47998, 47999, 48000` under its
**Settings**, or Moonlight pairs and lists the games but the stream fails with "control stream establishment failed".

Don't list the console itself as a host under ps5-tailscale's **Game streaming** (that's for Moonlight on the PS5 streaming
from a PC). ps5-tailscale then listens on the same ports on the console, the host can't open UDP 47999, and every stream
fails at the start, in Moonlight as "Starting RTSP handshake failed" (issue 24).

A contributor tested this on a PS5 Pro on 10.20 with Moonlight on iOS, and with a console in another home on 0.3.1; it isn't
tested here. Without a payload on the
console, a PC or router at home acting as a Tailscale subnet router works too; the friend then adds the console's LAN
address.

If audio and video freeze together, compare the same device and settings at home using the LAN address and
then the tailnet address. In [issue 80](https://github.com/Darkatek7/ProsperoSunshine/issues/80) the direct
tailnet path sometimes failed even at home. Using a separate subnet router worked for that tester for 11 minutes.
The host can keep handing data to its socket during a gap. Its send rate alone cannot confirm delivery.

### Over IPv6 (experimental)

Where the provider gives no public IPv4 address, IPv6 may be a way in without a relay. Add `address_family = both` to
`/data/prosperosunshine/sunshine.conf` and restart the host: it then listens on IPv6 as well as IPv4. (Up to
0.6.7-beta.3 that line made the host IPv6 only, and Moonlight over IPv4 no longer reached it.)

- Measured on 13.00 inside the home network only, over the console's link-local address: pairing held, and H.264 streamed
  without a missing frame, while IPv4 clients streamed as before. A stream from outside is **not tested here**. One user
  reports it working from another network over a global address (issue 64: firmware 12.20, HEVC at 1080p60, on 0.6.10).
- It stays experimental: there is no console with a global IPv6 address to measure it on.
- The console needs a global IPv6 address for it. The test console had only a link-local one, in a network whose PC has
  global ones, so check what yours has before you count on this.
- There is no NAT in front of IPv6: the router's firewall has to let the stream ports through to the console (TCP 47984,
  47989 and 48010, UDP 47998, 47999 and 48000) and nothing else. Not the web page (47990), the control socket (47995) or
  the ELF loader (9021).
- A device with a global IPv6 address counts as over the internet, at home too. Pair it over IPv4 at home first, or turn
  on **Pair over the internet** for the pairing.

If you try it from outside, an issue with `sunshine.log` and what happened helps, whichever way it went.

## Known limits

- On firmware 13.00, H.264 and HEVC stream at 1080p, 1440p or 4K, whichever the client asks for. On 13.00 and 10.20 a
  client asking for less than 1080p gets whichever of 720p, 540p and 360p is nearest to its request, so a weak client or Wi-Fi link has less to carry and decode: a PS Vita asking for 960x544
  gets 960x540, a Steam Deck (1280x800) 1280x720, and a 1600x900 screen still 1080p. These modes run at up to 30 Mbit/s (360p), 60 (540p) or 120 (720p), half of that at 30 fps,
  however much the client asks for, because 13.00 won't start them with more. Every other firmware streams 1080p whatever
  the request, and 10.20 does so for requests above 1080p, unless you turn on the
  [experimental switches](#testing-other-firmware). The frame rate follows the client: 30 or 60 fps.
- To stream 1440p or 4K without a 4K screen, start the console with the HDMI cable unplugged. A PS5 on 13.00 then outputs 4K,
  even with its resolution setting at 1080p. Unplugging the cable while the console runs keeps the output it had, so 1080p stays
  1080p. The host says so on the screen when a stream starts smaller than asked for that reason. This was measured with a 4K
  screen before, and it only works if your jailbreak starts without a screen. On 14.42 a user with a 1080p TV gets 1440p and 4K
  this way too, and there unplugging the cable, entering rest mode and waking the console was enough (issue 98).
- The console refuses 1440p and 4K capture in some titles (seen in a Mario 64 port and Teardown; GTA III works), and on 10.x
  while an app or game with a 1080p video output is in front (VLC for PS5, Black Myth: Wukong). A stream started then runs
  at 1080p. When such a title takes over during a 1440p or 4K stream, including one launched from Moonlight, the host ends
  the stream rather than change its size, which Moonlight for Windows can't follow: Moonlight shows "Connection
  terminated", and starting the stream again gets 1080p. A common cause is a title that switches the console's output to
  120 Hz (the Mario 64 port, RetroArch): at 120 Hz a standard PS5 captures 1080p at most, and the host's log names 120 Hz
  as the reason. With **Settings → Screen and Video → Video Output → 120 Hz Output** set to Off, such titles run at 60 Hz
  and 4K stays (measured on 13.00 with the Mario 64 port: a 4K stream came back at 4K when it started, and a new one got 4K).
  To keep 120 Hz Output on and the stream going, turn on **Follow the output's size** for the device on the
  [web page](#web-page) (Devices): its stream then goes on at 1080p, at the bitrate scaled down as for a stream that starts
  at 1080p. At the next title switch whose output takes the old size again (the 120 Hz game closed), it goes back to 1440p
  or 4K, with a second short gap in the picture while the capture reopens; if the console still refuses, it stays at
  1080p until the title switch after. A stream that starts while such a game is in front starts at 1080p and goes up
  the same way when the game closes. The setting counts per device: when several devices share a picture, the ones that
  follow go on at 1080p and the ones that don't end, and it goes back up only when every device on it follows and asked
  for that size. It is off by default (`follow_output_size = 1` in `sunshine.conf` turns it
  on for devices without their own setting), because the client has to handle a size change mid-stream: Moonlight for
  Windows with its default D3D11 decoder showed a broken picture for the rest of the stream (issue 39). Moonlight for
  Android on a Fire TV and Moonlight on an iPhone went down to 1080p and back to 4K with hardware decoding and kept a clean
  picture; other Android and iOS devices are likely to do the same.
- At 4K the console can show "Gameplay recording paused because you entered a blocked scene" shortly after the stream starts
  (seen in GTA III). The stream keeps running.
- HEVC and HDR are offered on firmware 13.00 and 10.20, elsewhere H.264 unless you turn on the
  [experimental switches](#testing-other-firmware). Clients that prefer HEVC pick it on their own. To force H.264, choose it in
  Moonlight's settings or set `hevc_mode = 1` in `sunshine.conf`, which also beats the switches; `hevc_mode = 2` keeps HEVC and
  turns HDR off.
- The bitrate is capped at 150 Mbit/s on firmware 13.00 and at 50 Mbit/s elsewhere, unless you turn on the
  [experimental switch](#testing-other-firmware). Above 50 Mbit/s it is measured only with a
  test client on wired LAN and a noise image at 4K, not yet with Moonlight or in a game. Games may stay well below what you set.
  With H.264, extreme images can exceed the setting: full-screen random noise reached about 140 Mbit/s at 4K and 35 Mbit/s at
  1080p, whatever was set.
- A second device can join a running stream as another player, with the same sound. Each device can get its own codec,
  dynamic range or resolution up to 1080p: the console runs a second capture channel next to the first for it. Not on
  firmware 14.x, where that channel is off (issue 101): there a second device needs the running stream's codec and dynamic
  range and gets its resolution. A device that
  asks for the same codec, dynamic range and resolution as a running stream shares that stream's picture, which costs the
  console nothing more. There are at most two channels: once both run, the host offers only their codecs and dynamic
  ranges, a further device joins the one with its codec and dynamic range and gets that channel's mode, and one whose
  Moonlight still asks for another dynamic range is refused with a message; one set to H.264 can't join while both run
  HEVC. A device asking for more than 1080p gets 1080p on the second channel. A stream that joined keeps the mode when the
  device holding the channel leaves. A contributor played with four players on 10.20. Each device's controller plays as
  the profile picked in Moonlight for its stream, and a further one on the same client as the next of that device's own
  profiles; from a game or the plain "PS5 Screen", a device without a list of its own plays as the console's user only
  on the host's device, and watches otherwise ([Profiles per device](#profiles-per-device)). The console asks nobody who
  uses a controller, so a Quick Play guest can't be added for now. The console sends one copy of the
  stream per player, so a friend over the internet doubles its upload. Moonlight shows another device's stream as running
  only on that device: pick the same game, or "PS5 Screen", to join it. While another device streams, quitting the app in
  Moonlight ends only your own stream; the last one to quit ends the app. A new stream from the same device replaces its
  old one. Measured here on 13.00 with the test client and a guest.
- Without `close_game_on_quit`, Moonlight for PC can still offer to quit a game from its app list, also when you pick another
  game, but that sends nothing to the host: it reports no running game once the stream has ended, so Moonlight skips its quit
  request and waits at "Quitting…". Close the game on the console instead. Other clients are untested.
- A real DualSense disconnects when the stream controller connects. Turned back on during the stream it stays without
  effect, because apps read only the controller that connected first; after the stream it works normally. The other way
  round, a controller that is already connected and not disconnected (seen with a second virtual pad) keeps the app, and
  only the console's home screen still reacts to Moonlight. If the stream controller does nothing in an app, turn the
  other controller off.
- Keyboard and mouse appear on the console the first time you use them in a stream ("Keyboard connected") and go when the
  stream ends. The console takes keys in its menus and in text fields once the on-screen keyboard is open. The mouse works
  only in games that support one (Planet Zoo does); the console's browser ignores it. Keys are sent by position as on a
  US keyboard, and the console's keyboard language setting decides what they type. Tested on 13.00 only.
- A device without a controller doesn't get the console's keyboard and mouse: its keyboard and mouse are a controller of
  its own ([Keyboard and mouse as a controller](#keyboard-and-mouse-as-a-controller)), also for the host, who then can't
  type into text fields with the keyboard; use the console's on-screen keyboard, connect a controller, or set
  `keyboard_mouse_pad = 0` in `sunshine.conf`. In Moonlight's absolute mouse mode the mouse stops at the edge of the
  window. Keys are remapped in `keyboard_profiles.txt` only, not in the app or the web page, and a game's own dead zone and
  top turning speed make the mouse feel unlike on a PC.
- Stereo is the default. **Surround** under Experimental lets Moonlight request 5.1 or 7.1.
  A six-channel stream can still contain only stereo. A [13.00 test](https://github.com/Darkatek7/ProsperoSunshine/issues/18#issuecomment-7707041014)
  showed signal on only two capture channels even with a display advertising six-channel LPCM.
  Speaker order for discrete surround remains unverified. In RC2, play a known channel test and compare the
  source levels in the web overview with what you hear. See [Testing other firmware](#testing-other-firmware).
- The DualSense speaker is not forwarded. In RC2 the web overview shows captured haptic packets, packets
  with signal and native blocks accepted by the host transport since startup. Check for an increase during
  a known effect. The client must still play those blocks. [Controller tests and limitations](docs/controller-compatibility.md).
- No AV1, touchscreen or microphone.
- HDR has been seen on two real setups so far: Moonlight on an HDR TV (4K), and Moonlight on Windows with an HDR display and
  hardware decoding (1080p, since 0.2.4), one game each. The capture provides no HDR metadata, so the host sends the usual
  HDR10 values, and other screens may handle that differently. Screenshots that Windows takes of an HDR stream look washed out
  or burnt; that's the screenshot, not the stream.
- The pad's touchpad and motion sensors are measured with the test client only, not yet with a real Moonlight client or in a game
  that uses them. The host estimates orientation from Moonlight's accelerometer and gyro readings, and on 13.00 a title read
  it as the host wrote it (test client). Heading can drift, and tilt controls in games still need a console test.
- Moonlight knows only the classic two-motor rumble. Games that drive the DualSense's haptics instead send nothing to your
  controller, unless **Vibration** in the app's Settings turns those haptics into a rough two-motor rumble, or with Native
  sends them as they are to a client with Vibepollo's waveform extension (see below). Whether your device vibrates also
  depends on the Moonlight client.
- **Rest mode:** when the console goes to rest mode, the host ends its streams first, while the console still runs it:
  Moonlight shows the stream as ended, the stream's controllers leave the console and the capture session closes. The
  host itself stays and goes on after waking. Where rest mode took its ports, it starts its services again once the
  console works again, so Moonlight can connect as before. A contributor measured this on 11.40: six sleeps in one host
  process, two of them with a 4K stream running, and a new stream after each wake; later also with a game open and the
  ports gone each time. Other firmwares aren't tested. Without it, a stream running into
  rest mode left the host unreachable after waking in one test, and froze a console on 11.40 in one of three tries by
  that contributor. `end_streams_on_rest = 0` in `sunshine.conf` lets streams run into rest mode as before. If the host
  doesn't answer after waking, restart it from the app or restart the console.
- Adaptive triggers work with Moonlight on a PC and a DualSense; the other official clients ignore them. A user reports them
  working with R3VALATiON's Artemis fork on Android and a DualSense over Bluetooth. Only Teardown has been tested. If a stream
  ends during an effect, the trigger stays stiff until you connect again, because Moonlight doesn't reset it.
  If a game's knock on firing is too hard, **Trigger knock** under Controller in the app's Settings turns it down
  (`trigger_knock_strength` in `sunshine.conf`, 0 to 100, 100 unless set, 0 for no knock; read within seconds while the
  host runs, so Save is enough).
- PS5 games send their vibration through a haptic channel and leave the classic motors alone. The host passes that channel
  on during a stream: **Vibration** under Controller in the app's Settings (`haptic_mode` in `sunshine.conf`) is Native
  unless set (off up to 1.0.0-rc.4). Off (`haptic_mode = off`) turns it off. Rumble (`haptic_mode = rumble`) sends the
  channel's level as rumble, a rough match for a DualSense on the console; **Vibration
  level** (`haptic_strength`, 0 to 200, 100 unless set) sets the strength. Both are read within seconds while the host
  runs, so Save is enough. A game with rumble of its own keeps it. The channel is one for the whole console, so only the
  host's controller gets this rumble, not a second player's. Measured on 9.60 and 13.00. With Artemis on Android, a DualSense
  over Bluetooth vibrates only with the client's rumble emulation on.
  **Native** (`haptic_mode = native`) sends the channel itself to a client that plays DualSense haptics, as
  Vibepollo does (its waveform extension, message `0x5601`): the controller gets the game's haptic waveform. The console's
  channel has 3 kHz, the rate a DualSense gets over Bluetooth from the console; the extension carries 48 kHz, so the host
  joins each sample to the next with a straight line. As with Rumble, the channel goes only to the client driving the host's
  controller: as the waveform if that client plays it, as rumble if not, and a second player's controller gets neither. A
  client also gets rumble if its stream's control connection isn't encrypted (control v2) or lacks the extension's channel;
  the log says why. Clients that play it are Nightjar (Android and Mac with the DualSense on a USB cable; turn on **USB
  DualSense driver** and **USB DualSense audio and haptics** under Controller), Delos (Android, USB) and Nonary's Moonlight
  fork (Windows and Linux). By its source, ProsperoLight (another PS5) plays it too; we haven't tried it with this host. On 13.00 the waveform reached our test client in full, about 184 blocks a second; we haven't
  felt it with a real client, the contributor who added it uses it daily with Delos and Nightjar. If the host stops while
  the channel is open, or a call into it crashes, the host leaves `haptic_blocked` in `/data/prosperosunshine/` and keeps
  the channel closed from then on. The app's home page and the web page's overview say so while Vibration is on. To let it
  try again, use **Clear the block and try again** (in the app under Settings → Vibration, on the web page in the overview)
  or delete the file. If the channel crashes again, the running stream ends and the block comes back.
- Moonlight can't wake the console. It wakes a host with a Wake-on-LAN packet, and the PS5 ignores those: it only wakes for
  Remote Play's own wake message. The host can't help either, because the console stops it in rest mode. To wake the console
  from your phone, use a Remote Play client that can wake it, such as chiaki-ng, then start Moonlight.
  Without a PSN account, [ps5-wakeup](https://github.com/second-reality/ps5-wakeup) wakes a console in rest mode through its
  Spotify Connect service, by its author's account ([issue 69](https://github.com/Darkatek7/ProsperoSunshine/issues/69)); we haven't tested it.
  A console that is fully off needs extra hardware: the separate project
  [PS5 Remote](https://github.com/cosmicflow2512/ps5-remote-esp32) uses an ESP32 to turn it on over Bluetooth and to run
  menu macros, such as signing in and starting the jailbreak. We haven't tested it, and the host doesn't talk to it.
- Starting or quitting a game briefly takes the capture resource away: video and audio pause for about 2 seconds
  and then resume on their own.
- After a hard network drop, held controller input is released after about 2 seconds.

## Troubleshooting

- **Picture freezes or stutters when the TV turns off.** Turn the TV back on as a check. If that helps, try
  disabling HDMI-CEC on the **TV** or setting the **PS5 output** to 1080p. These helped users in
  [issue 73](https://github.com/Darkatek7/ProsperoSunshine/issues/73). Changing Moonlight's resolution alone
  leaves the HDMI output as it was. Overview warns after three capture losses on one channel within ten seconds.
  Other causes can produce the same warning. Include the TV model, firmware and diagnostic report if it persists.

- **Moonlight cannot find the console:** Moonlight normally lists it on its own (mDNS, confirmed on iPhone). If not, for
  example because the network blocks multicast, add it by IP.
- **Connection fails or stalls:** make sure nothing blocks TCP 47984, 47989, 48010 and UDP 47998-48000 between the
  client and the console (client or router firewall).
- **iPhone:** works. An earlier bug (sound but no picture, because the host announced HEVC) is fixed.
- **Black or paused picture for a moment:** expected when a game starts or exits (see limits).
- **HEVC stutters on an Android TV box while Moonlight's statistics show 60 fps:** a known problem of Moonlight for Android
  with Amlogic's HEVC decoder (`c2.amlogic.hevc.decoder`, for example in the onn. 4K Streaming Box and the Xiaomi TV Stick).
  With the low-latency options Moonlight asks for, it shows only a few frames a second
  ([moonlight-android#1584](https://github.com/moonlight-stream/moonlight-android/issues/1584),
  [#1610](https://github.com/moonlight-stream/moonlight-android/issues/1610)). Use H.264 on such a device until Moonlight
  has a fix. Issue 61 has the details, including an unofficial build without those options that played HEVC smoothly.
- **Controller works on the home screen but not in an app:** turn off other controllers connected to the console (see
  limits).
- **The TV switches to the PS5 when a stream starts:** the console sends HDMI-CEC One-Touch Play when the host adds the
  stream's controller, as it does for a real controller turning on (issue 41). Turn off Settings → System → HDMI →
  **Enable One-Touch Play**; HDMI Device Link can stay on. A real controller then won't switch the TV either.
- **Paired devices are gone and Moonlight asks for a PIN again:** the host keeps its identity and the paired devices in
  `/data/prosperosunshine/sunshine_state.json`. If it can't read that file at start, it leaves the file as it is, saves no
  new pairing until the next start, and says so in `sunshine.log`; restart the host. A file that isn't valid JSON is moved to
  `sunshine_state.json.corrupt` (then `.corrupt.1`, `.corrupt.2`, ...; an older backup is never replaced). When the file is
  missing and such a backup still holds the devices, `sunshine.log` names it. To use it again, stop the host (`QUIT` on the
  control socket), rename the backup to `sunshine_state.json` and start the host. Devices removed after the backup was
  made are paired again by that, so remove them once more afterwards. A pairing made in between is in the new file only.
- **Other firmware:** 13.00 and 10.20 are tested. On other versions capture is refused if the system-library lookups fail;
  if they succeed it runs, untested. The kernel log says which case applies. See [Testing other firmware](#testing-other-firmware).
- **Diagnosis:** the app's **Diagnostics** page collects a report for a bug report, without addresses, device names, ids or
  game titles. While the page is open and the host runs, a phone or PC in the same network can open it at
  `http://<console-ip>:47996`; it is also saved as `/data/prosperosunshine/diagnostics.txt`. For more detail, install the
  [debug build](#debug-build), reproduce the problem once and post its report.

## Debug build

Every release also comes as a debug build, `PPSA47989-debug.zip` (and `prosperosunshine-<version>-debug.tar.gz`), built by
CI from the same commit as the normal one. It has the same features and only says more about what the host does. It is for
reporting a problem, not for daily use:

1. Install `PPSA47989-debug.zip` the way you installed the app: it is the same title and replaces the app's folder.
2. Reproduce the problem once.
3. Open **Diagnostics** and post the report. Every report says which build it came from: the host's version reads
   `<version>-debug` there, in `host_diag.log`, in `sunshine.log` and on the web page, and the app shows "debug" next to its
   version on the home screen.
4. Install the normal `PPSA47989.zip` again.

What the debug build adds:

- **Log level `debug`** in `sunshine.log` unless `min_log_level` in `sunshine.conf` says otherwise. The kernel log stays at
  `info` in both builds, whatever `min_log_level` says: each line there is written right away, about 5 ms each, and debug
  lines there slowed the sound down.
- **A `->` line before each call that can hang** in `host_diag.log`, on disk before the call is made: Avcap2 (OpenVideo,
  Start, SetVideoBitrate, OpenAudio, Stop and Close), the ResourceArbitrator, binding each port, and stopping the services
  (`QUIT`, `RELISTEN`). If the host hangs, the last `->` line names the call it stopped at.
- **A self-check at start**, before the services listen (so never during a stream), in a second or two: the firmware and
  whether the console is a Pro, whether the ResourceArbitrator calls are found by NID or by the table, which of the host's
  ports another process holds, whether the mDNS socket comes up, and a capture opened (without starting it) in the mode a
  1080p60 H.264 client gets. Its lines in `host_diag.log` start with `selfcheck`; the last one counts the problems.
- **A stats line per stream every 5 seconds** in `sunshine.log`: the codec and mode delivered, the bit rate asked for and sent,
  the round-trip time, the recoveries and the frames the client reported missing, without who it is. The normal build writes
  it too with `min_log_level = debug`.
- **Two lines on how evenly the capture delivers frames** in `sunshine.log`, after each open and every 5 minutes
  (`PS5 video: channel 0 HEVC descriptor over 300 frames ...`). They help with streams that stutter on a firmware not
  measured here. The normal build writes them too with `min_log_level = debug`.
- **The home masked and floods held back:** in `host_diag.log`, `sunshine.log` and the kernel log, addresses become
  `<lan-1>`, `<tailscale-1>`, `<link-1>` or `<public-1>` and MAC addresses `<mac-1>` (see "What the files hide" below),
  host names in URLs and `Host` headers `<host-1>`, and the ids and the device name a client sends `<id-1>` and
  `<name-1>`. A kind of line that repeats (the same text with other numbers) is written 10 times in
  10 seconds, then the next line says how many were held back and shows the last one.
- **Line numbers for crashes:** CI keeps the debug host with its line info (`prospero_sunshine.debug.elf`) and the link map
  as a workflow artifact, `prosperosunshine-debug-symbols-<commit>`, not in the zip. The host in the zip has the same code,
  so `llvm-addr2line -f -e prospero_sunshine.debug.elf <address>` turns a crash address from the kernel log into a function,
  file and line.
- **A remote log, off unless you add it:** with `remote_log = <IPv4 address>[:<port>]` in `sunshine.conf`, each line of
  `sunshine.log` and `host_diag.log` (masked as above) also goes to that address as UDP syslog, port 514 unless given, for
  example to a small server at home that keeps the last lines when the console hangs. Only an address you type in is used,
  nothing is sent anywhere else, and the normal build ignores the line.
- **A switch for testing the app's way through the host, off unless you add it:** with an empty file `app_through_host`
  in `/data/prosperosunshine/`, the debug app reads and writes its files through the running host, as on a console where
  it can't use that folder itself, and Diagnostics says "files through the host: yes, forced by app_through_host". Delete
  the file afterwards. The normal app ignores it.

In every build:

- **No secret reaches the logs.** At debug level Sunshine logs the arguments of each request, among them the stream's
  encryption key and the pairing handshake, and the client's certificate: their values are written as `<hidden>` and
  `<certificate>`. The PIN, the web page's login, certificates and keys are never logged, and nothing is uploaded: the logs
  stay on the console until you share them. The values that tie a stream's UDP packets to it (`X-SS-Ping-Payload`,
  `X-SS-Connect-Data`, the payload of "Received ping") are hidden as well.
- **What the files hide.** The report (`diagnostics.txt`, the page on port 47996, the web page's report) hides what could
  name you: addresses become `<lan-1>`, `<tailscale-1>`, `<link-1>` or `<public-1>`, MAC addresses `<mac-1>`, host names
  `<host-1>`, device names `<device-3fa2>` (the four characters are the start of the device's uuid, which shows as
  `<uuid-3fa2>`), the console's name `<console-name>`, client ids `<id-1>` and game titles `<title>`. The same value has
  the same tag throughout, so you can still follow one client; `127.0.0.1` and `0.0.0.0` stay. The debug build masks its
  log files the same way as it writes them. The normal build's `sunshine.log` stays readable for you, with the addresses
  of your home network and the names of games in it, but never holds a public address (`<public-1>`): post the report,
  not the raw files. `<tailscale-N>` is the range 100.64.0.0/10, which some providers' NAT uses too.
- **`host_diag.log` lines start with the milliseconds since the host started**, and the first line names the time it
  started, so they line up with `sunshine.log` and the kernel log. `diag_timestamps = 0` in `sunshine.conf` turns that off.
- **`host_diag.log` keeps the start of a problem:** up to 1 MiB, then it moves to `host_diag.log.1` and starts again with its
  first line. The last run's file is kept as `host_diag.log.1` too, so starting the host again after a crash doesn't wipe it.
  The diagnostics report shows the last lines of both.

## Testing other firmware

HEVC, HDR, 1440p and 4K, and the modes below 1080p stay locked on firmware where nobody could check them. If you have such a
console, you can turn them on yourself and help find out. Users report HEVC working that way on 10.40, 11.40, 12.20, 12.40,
12.70 and 13.60, and 1440p or 4K on 11.40, 12.40 and 13.60 ([What is verified](#what-is-verified)); elsewhere nobody has
tried, so it may fail.

1. In the app, open **Settings**. Under **Experimental**, turn on what you want to try: HEVC (8 bit), HDR (10 bit), 1440p
   and 4K, a bitrate cap of 150 instead of 50 Mbit/s, or 720p, 540p and 360p. On firmware where a function is verified, its switch
   says it isn't needed. HDR also offers HEVC. The bitrate switch has no effect on firmware 10.x, because the encoder takes no
   bitrate there, and says so.
2. Choose **Save and restart host**.
3. Start a stream in Moonlight with that setting, for example with HEVC chosen as the codec, 4K or 720p as the resolution, or a
   bitrate above 50 Mbit/s. Check that the picture and sound are right.
4. Open the app's **Diagnostics** page and post the report in a [GitHub issue](https://github.com/Darkatek7/ProsperoSunshine/issues),
   whether it worked or not. Add your Moonlight client and what you saw on the screen. The report has no addresses, device names
   or ids in it.

**H.264 on firmware below 11 (8.x to 10.x):** these versions cut every 1080p H.264 frame into 34 slices, and Moonlight on
Windows then shows a white or black picture with hardware decoding. The slice fields that 0.3.1 sets don't change that on 10.20
(measured by a contributor), so set Moonlight's **Video decoder** to **Force software decoding** for H.264, or use HEVC on
10.x. HEVC failed at its first frame on 8.60 (issue 57). The app's home screen says so when a stream's frames come in more
slices than the hardware decoders take, and its **Diagnostics** page shows `first frame has N slices` (it is in
`host_diag.log`, not in `sunshine.log`); on another version below 11, the number helps.

**Surround:** turn on **Surround** under Experimental, set Moonlight to 5.1 or 7.1 and play a game with surround sound for a
minute. `sunshine.log` gets a line `12-channel levels` every 30 seconds; post a few of them with what you heard from which
speaker. That shows which channel is which.

**When it fails:** the host tries each function in more than one way. If every way fails, it turns that function off until it
restarts and offers H.264, 1080p and 50 Mbit/s again. A high bitrate falls back to 50 Mbit/s and a larger or smaller mode to 1080p within
the same stream; a smaller mode that already ran comes back with the next stream. With HEVC or HDR the
stream that failed ends with an error, because the client set itself up for that codec: start it again and it runs with what
the host still offers. If the client keeps asking for HEVC, choose H.264 in its settings. If the host itself goes down during a try,
start it again; it then keeps that function off for that run. To try again, restart the host, and to stop testing, turn the
switch off and choose **Save and restart host**.

## Development control socket

The host listens on TCP **47995** with a line-based control socket: `STATUS`, `PAIRINGS`, `PIN [<id>] <pin> [name]`,
`DEVICES`, `STREAMS`, `ENDSTREAM <uuid>`, `RENAME <uuid> <name>`, `UNPAIR <uuid>`, `FOLLOWSIZE`,
`SETFOLLOWSIZE <uuid> <on|off|unset>`, `REPORT`, `AUTOLOAD [ON|OFF]`, `RELISTEN`, `PROBE`,
`CANCELPIN <id>`, `WEBLOGIN [SET <user> <password>|ON|OFF|FORGET]` and `QUIT`. It is **unauthenticated**. By default it listens on `127.0.0.1` only (ROADMAP P9.1), so the app on the
console can use it but the LAN cannot. Creating the empty file `/data/prosperosunshine/control_lan` re-enables LAN
access for development. Do this only on trusted networks.

## Building from source

Requires Docker; development happens on Linux. The image contains LLVM 18 and the
[PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk) v0.45 (hash-checked), with its start-up code from a newer commit; all third-party sources are pinned
with SHA256 in `deps.lock`. From the repository root:

```sh
docker build -t prosperosunshine-sdk:v0.45 -f scripts/Dockerfile .
docker run --rm -e PROSPERO_COMMIT=$(git rev-parse --short=8 HEAD) --mount type=bind,source="$PWD",target=/repo prosperosunshine-sdk:v0.45 bash scripts/build.sh
```

On Windows, `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1` builds the image if it is missing and
runs the same. On a machine with little RAM, add `--memory=6g --memory-swap=6g` to the `docker run`, so that a memory spike
stops the build container rather than the machine.

The first run builds the dependencies into `out/deps` (around 30 minutes, mostly Boost). The host is
`out/prospero_sunshine.elf`; `firmware_probe.elf` and `host_restart.elf` go into the release archive too and
`relaunch_helper.elf` into the host (all three from `src/payloads/`), the other ELFs are hardware probes (`src/probes/`). The app builds in its own image, with a Docker volume
that needs the ps5-opengl SDK once (`app/README.md`, "Building"; on Windows `app/build.ps1` does all of it):

```sh
docker build -t prosperosunshine-app:2 -f app/Dockerfile app
docker run --rm --mount type=bind,source="$PWD",target=/repo --mount type=volume,source=prosperosunshine-app-cache,target=/cache prosperosunshine-app:2 bash app/build.sh
```

`bash scripts/package.sh` packs the release archive. The [debug build](#debug-build) is `-e PROSPERO_DEBUG=1` (`scripts/build.ps1 -Debug`; into `out/debug`, with
`prospero_sunshine.debug.elf` and `prospero_sunshine.map` next to the host), `-e APP_FLAVOR=debug` for the app
(`app/build.ps1 -Debug`; `build/app-debug/PPSA47989-debug.zip`) and `PROSPERO_DEBUG=1 bash scripts/package.sh`; CMake's
switch is `-DPROSPERO_DEBUG=ON`. The host names its commit in `host_diag.log` and the diagnostics report. The command above,
`scripts/build.ps1` and CI pass it in with `PROSPERO_COMMIT`; without it, git in the container can't see the repository of a
git worktree, and the host says `unknown`. Portable unit tests:

```sh
docker run --rm --mount type=bind,source="$PWD",target=/repo prosperosunshine-sdk:v0.45 bash scripts/test.sh
```

An automated Moonlight-protocol test client (pairing, smoke test, reconnects, packet loss, A/V sync) is in
`tools/moonlight/`.

## Credits

- **Special thanks to [EnriqueWood](https://github.com/EnriqueWood)**, who made firmware 10.x work and keeps testing on a
  PS5 Pro: the 10.x capture record, HEVC and HDR on 10.20, the modes below 1080p and how they reopen, the encoder's quality
  on 10.x, game audio that survives a capture reopen, the check before a game launch, and the option to close the game when
  you quit in Moonlight. He also played co-op with four players over the internet, tried several controllers on one client
  and HDR on Windows, came up with remote co-op and the PS button lock, and added ProsperoSunshine's ports to
  [ps5-tailscale](https://github.com/holdmysocks/ps5-tailscale). Thank you!
- Thanks to everyone who tested on their own console and firmware and reported back in the issues, and to
  [BuffMcBigHuge](https://github.com/BuffMcBigHuge) for the surround measurements on 13.60.
- The host is built on [Sunshine](https://github.com/LizardByte/Sunshine) and
  [moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c), with the
  [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk).
- The capture record layout for firmware 13.60 comes from [PlayBridge](https://github.com/ramalhoboss/PlayBridge) and
  [ps5-stream8](https://github.com/lescanotomas/ps5-stream8). According to [seregonwar](https://github.com/seregonwar),
  both build on the analysis of seregonwar's PBS (PlayStation Broadcast System) payload. The record size for 12.40 comes
  from a log in the [PBS issue tracker](https://github.com/seregonwar/PBS-Public-Issues-Tracker).

## License

GPL-3.0-only, like Sunshine, which this project builds on (`LICENSE`). Third-party components, their licences and
the patches applied to them are listed in `docs/licenses.md`; what a release must bundle is in `docs/THIRD_PARTY.md`.
The build installs third-party licence texts to `out/deps/licenses`.
