#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Cross-check a run_smoke log against stream_test timing data. Never copy raw log lines to the report."""
import argparse
import csv
import json
from pathlib import Path
import re

from stream_timing import summarize


def check(log, rows, seconds, codec):
    def number(field):
        matches = re.findall(r"^" + re.escape(field) + r"(?:=|[ \t]+)([0-9]+)(?=[ \t]|$)", log, re.M)
        if len(matches) != 1:
            raise ValueError(f"expected exactly one {field} reading")
        return int(matches[0])

    def failed_blocks(kind):
        matches = re.findall(r"^rtp_" + kind + r"[ \t]+.*?\bfec_failed=(\d+)\b", log, re.M)
        if len(matches) != 1:
            raise ValueError(f"expected exactly one RTP {kind} summary")
        return int(matches[0])

    start = end = None
    audio = 0
    sequence_error = False
    last_audio = last_pts = None
    worst_audio = worst_video = 0
    worst_frame = pts_delta = None

    def observe():
        nonlocal start, end, audio, sequence_error
        nonlocal last_audio, last_pts, worst_audio, worst_video, worst_frame, pts_delta
        for row in rows:
            if row and row[0] == "V":
                arrived, pts = int(row[3]), int(row[4])
                if end is not None and arrived - end > worst_video:
                    worst_video = arrived - end
                    worst_frame = int(row[1])
                    pts_delta = (pts - last_pts) / 1000 if pts > last_pts else None
                end, last_pts = arrived, pts
                if start is None:
                    start = end
            elif row and row[0] == "A":
                if len(row) != 5:
                    raise ValueError("invalid audio sequence")
                sequence_error |= int(row[1]) != audio
                at = int(row[2])
                if last_audio is not None:
                    worst_audio = max(worst_audio, at - last_audio)
                last_audio = at
                audio += 1
            yield row

    result = summarize(observe())
    if start is None:
        raise ValueError("no video rows")
    span = end - start
    result.update(codec=codec, video_seconds=span / 1_000_000, audio_packets=audio,
                  max_audio_gap_ms=worst_audio / 1000, frame_after_max_gap=worst_frame,
                  presentation_delta_ms=pts_delta,
                  audio_errors=number("audio_decode_errors"), decoded=number("nb_read_frames"),
                  video_fec_failed=failed_blocks("video"), audio_fec_failed=failed_blocks("audio"),
                  audio_drop_events=log.count("Network dropped audio data"),
                  width=number("width"), height=number("height"))
    issues = []
    if span < seconds * 1_000_000:
        issues.append("short_video_span")
    if result["frames"] != number("video_frames") or result["frames"] != result["decoded"]:
        issues.append("frame_count_mismatch")
    if result["missing_numbers"] or number("video_frame_gaps"):
        issues.append("video_gap")
    if result["gaps_100ms"]:
        issues.append("video_pause")
    if result["video_fec_failed"] or result["audio_fec_failed"]:
        issues.append("fec_failure")
    if worst_audio >= 100_000:
        issues.append("audio_pause")
    if result["audio_drop_events"]:
        issues.append("audio_drop")
    if not audio or sequence_error or audio != number("audio_packets") or result["audio_errors"]:
        issues.append("audio")
    if number("terminated_by_host") or number("stream_test exit code:"):
        issues.append("interrupted")
    if re.findall(r"^codec_name=(\S+)$", log, re.M) != [codec]:
        issues.append("codec_mismatch")
    if "DECODE_OK" not in log.splitlines():
        issues.append("decode")
    result["issues"] = issues
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("timing", type=Path)
    parser.add_argument("--seconds", type=int, default=7200, help="minimum first-to-last video span")
    parser.add_argument("--codec", choices=("h264", "hevc"), required=True)
    args = parser.parse_args()
    if args.seconds <= 0:
        parser.error("seconds must be positive")
    try:
        with args.timing.open(newline="", encoding="utf-8") as source:
            report = check(args.log.read_text(encoding="utf-8", errors="replace"), csv.reader(source),
                           args.seconds, args.codec)
    except (ValueError, IndexError, OSError, csv.Error, OverflowError):
        parser.error("incomplete or invalid smoke log or timing file")
    print(json.dumps(report, indent=2))
    raise SystemExit(bool(report["issues"]))
