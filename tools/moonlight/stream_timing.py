#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Summarize client arrivals from stream_test --timing-log, without reading the media."""
import argparse
import csv
import json
import math
from pathlib import Path


def summarize(rows):
    previous = first = start = None
    gaps = []
    missing = payload = 0
    for row in rows:
        if not row:
            continue
        if row[0] == "H":
            if start is not None or previous:
                raise ValueError("use one timing file per stream")
            start = int(row[1])
        elif row[0] == "V":
            _, number, _, timestamp, _, size = row
            frame, at, size = int(number), int(timestamp), int(size)
            if start is None or at < start or size < 0:
                raise ValueError("missing header or invalid timing record")
            if previous is None:
                first = at
            else:
                last_frame, last_at = previous
                if frame <= last_frame or at < last_at:
                    raise ValueError("video frames or times out of order")
                gaps.append(at - last_at)
                missing += frame - last_frame - 1
                payload += size
            previous = frame, at
    if not gaps or previous[1] == first:
        raise ValueError("need at least two distinct video arrival times")
    elapsed = previous[1] - first
    gaps.sort()
    return {
        "frames": len(gaps) + 1,
        "missing_numbers": missing,
        "first_frame_ms": (first - start) / 1000,
        "fps": round(len(gaps) * 1_000_000 / elapsed, 2),
        "video_kbps": round(payload * 8000 / elapsed),
        "p95_ms": gaps[math.ceil(0.95 * len(gaps)) - 1] / 1000,
        "p99_ms": gaps[math.ceil(0.99 * len(gaps)) - 1] / 1000,
        "max_ms": gaps[-1] / 1000,
        "gaps_100ms": sum(gap >= 100_000 for gap in gaps),
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    try:
        with args.log.open(newline="", encoding="utf-8") as source:
            print(json.dumps(summarize(csv.reader(source)), indent=2))
    except (ValueError, IndexError, OSError, csv.Error) as error:
        parser.error(str(error))
