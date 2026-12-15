# Controller and audio checks for RC2

The web overview shows audio activity while a stream is active. The channel numbers start at zero,
as in the host log. Compare the levels while playing known test tones. The requested count is the
widest layout requested by any active stream. Two streams can share one source.

## What has been observed

| Client and setup | Evidence | Still open |
| --- | --- | --- |
| Windows Moonlight 6.2.0, firmware 4.03 | [Contributor build](https://github.com/Darkatek7/ProsperoSunshine/pull/85) streamed H.264 with game audio and accepted virtual pad input | RC2 on 4.03, other 4.x versions and controller output effects |
| Nightjar 7.9.0 and Nonary Moonlight 6.1.0-vrr18, Windows, PS5 Pro 10.20 | [0.9.4 debug report](https://github.com/Darkatek7/ProsperoSunshine/issues/68#issuecomment-7708417158) confirmed light bar and adaptive triggers. The controller speaker was silent. Vibration was set to Off. | Repeat with Native enabled over USB |
| Android and macOS Nightjar, Android Delos | [Contributor experience](../README.md#known-limits) with native haptics over USB | Playback with RC2 and other transports |
| Linux test client, firmware 13.00 | Earlier host tests received about 184 native blocks per second. See [haptic measurements](re/haptics.md). | Physical controller playback |

## Read the counters

Select **Vibration** in the app, then repeat a known effect with the same game, client and controller.
The host counts packets since startup. Compare changes during the effect, especially if other sessions ran earlier.

- **Captured packets** counts reads from the console haptic channel. **With signal** counts those with a peak
  of at least 0.001 before strength scaling. A quiet menu can produce silent packets.
- **Native blocks sent** counts 5 ms waveform blocks accepted by the host transport. **Send failures**
  counts unsuccessful attempts. The host cannot measure the vibration felt at the controller.
- Native can fall back to rumble for an incompatible client. Rumble uses the motor path, so a zero native
  count is expected. Off disables capture even with strength set to 100%.
- The controller speaker uses a separate channel. The [capture notes](re/avcap2-exports.md) identify
  its entry points on 13.00. The packet format, controller assignment and simultaneous use with game
  audio still need a live test. The host does not send speaker audio.

## Stereo and surround

With Surround enabled and a 5.1 or 7.1 client, the host requests a 12-channel source. The meters show
the input before speaker mapping. If only channels 0 and 1 carry a known center-only test signal,
check the HDMI receiver's incoming LPCM status and compare it with the meters. A display advertising
six channels describes its capabilities. It cannot establish how many independent channels reach capture.
See [issue 18](https://github.com/Darkatek7/ProsperoSunshine/issues/18) for two reported setups.
