# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import runpy

summarize = runpy.run_path(str(Path(__file__).resolve().parents[1] / "tools/moonlight/stream_timing.py"))["summarize"]
header = ["H", 1000]


def frame(number, at):
    return ["V", number, 0, at, 0, 1000]


rows = [header, frame(1, 2000), ["A", 0, 2400], frame(2, 22000), frame(4, 122000)]
assert summarize(rows) == dict(frames=3, missing_numbers=1, first_frame_ms=1, fps=16.67, video_kbps=133,
                               p95_ms=100, p99_ms=100, max_ms=100, gaps_100ms=1)
normal = [header] + [frame(i, 1000 + i * 16000) for i in range(100)]
stats = summarize(normal + [frame(100, 2000000)])
assert stats["p99_ms"] == 16 and stats["max_ms"] == 415
for bad in ([], rows[:2], rows + [header], rows + [frame(4, 140000)], rows + [frame(5, 110000)]):
    try:
        summarize(bad)
    except ValueError:
        continue
    raise AssertionError(bad)
print("PASS stream timing")
