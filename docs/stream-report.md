# Comparing streams

Use the same Moonlight device, codec, resolution, HDR setting, bitrate and game scene for each run.
Keep each run about the same length. Note the client version separately. Avoid starting or closing a game
during the comparison because that can interrupt capture.

1. For a TV problem, keep HDMI connected. Run once with the TV on and once in standby. Record the TV model,
   HDMI-CEC setting and PS5 output resolution. If the second run fails, repeat with only one change, such as
   1080p output. Leave the console awake throughout.
2. For a remote problem, keep the display unchanged. Run on LAN, then through the console's Tailnet address,
   then through a subnet router. Use the same remote connection for the last two runs. Select the route you
   actually used. Packet size and a local forwarding address cannot distinguish these paths.
3. Before disconnecting, note any dropped frames shown by Moonlight. Leave the count blank if it only shows
   a percentage. After disconnecting, open **Overview → Recent streams → Stream report**. Fill in the conditions
   and download one file per run. These entries stay in the browser and reset when you open another report.

## Reading the numbers

- `capture_losses` counts interruptions while this stream held or shared the capture. A rise only in standby
  warrants checking HDMI and TV settings. It cannot establish the cause by itself.
- `rtt_ms` and `peak_rtt_ms` are the last and highest observed control ping. The host samples about once per second.
  Brief spikes or a failure just before disconnect can be missed.
- `sent_kbps` measures average outgoing video including error correction. It cannot confirm delivery.
  `recoveries` counts requests for a new picture, including startup requests. `missing_frames` counts only
  losses the client explicitly identified. It can stay at zero during a freeze.
- `client_drops` is your Moonlight reading. If it rises on just one route while capture remains steady,
  compare that route with the working one. Record any audio gaps separately.

A question mark means no reading. If setup failed before a stream appeared, there may be no report.
Include the failed step and any Moonlight error when reporting that case.
