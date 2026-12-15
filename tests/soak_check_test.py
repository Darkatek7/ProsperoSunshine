#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import csv
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1] / "tools/moonlight"
sys.path.insert(0, str(TOOLS))
from soak_check import check

LOG = """private launch data
video_frames 12
video_frame_gaps 0 (missing frame numbers: 0)
rtp_audio packets=1 fec_failed=0
rtp_video packets=2 fec_failed=0
audio_packets 1
audio_decode_errors 0
terminated_by_host 0
stream_test exit code: 0
codec_name=hevc
width=1920
height=1080
nb_read_frames=12
DECODE_OK
"""
TIMING = """H,0
V,1,1,100,0,500
A,0,200,0,0
""" + "".join(f"V,{i+1},0,{100 + i*1000000//11},0,200\n" for i in range(1, 12))


def report(log=LOG, timing=TIMING, seconds=1):
    return check(log, csv.reader(timing.splitlines()), seconds, "hevc")


class SoakTest(unittest.TestCase):
    def test_exact_span(self):
        result = report()
        self.assertEqual(result["issues"], [])
        self.assertEqual(result["video_seconds"], 1)
        self.assertNotIn("private", str(result))

    def test_short(self):
        self.assertEqual(report(seconds=2)["issues"], ["short_video_span"])

    def test_mismatch(self):
        for old, new, issue in [
            ("nb_read_frames=12", "nb_read_frames=1", "frame_count_mismatch"),
            ("video_frame_gaps 0", "video_frame_gaps 1", "video_gap"),
            ("audio_packets 1", "audio_packets 2", "audio"),
            ("audio_decode_errors 0", "audio_decode_errors 1", "audio"),
            ("terminated_by_host 0", "terminated_by_host 1", "interrupted"),
            ("exit code: 0", "exit code: 124", "interrupted"),
            ("hevc", "h264", "codec_mismatch"),
            ("DECODE_OK", "no DECODE_OK", "decode"),
        ]:
            with self.subTest(field=old):
                self.assertEqual(report(LOG.replace(old, new))["issues"], [issue])
        self.assertEqual(report(timing=TIMING.replace("V,12", "V,13"))["issues"], ["video_gap"])

    def test_missing_or_duplicate(self):
        for log in ["", LOG + LOG]:
            with self.assertRaises(ValueError):
                report(log)
        self.assertEqual(report(timing=TIMING.replace("A,0", "A,1"))["issues"], ["audio"])

    def test_loss_without_missing_frames(self):
        log = LOG.replace("fec_failed=0", "fec_failed=1", 1) + "lc: Network dropped audio data\n"
        timing = TIMING.replace("1000100", "1020100")
        self.assertEqual(report(log, timing)["issues"], ["video_pause", "fec_failure", "audio_drop"])

    def test_receive_pause_with_regular_presentation_times(self):
        timing = TIMING.replace("1000100,0,", "2500100,16667,") + "A,1,100200,0,0\n"
        result = report(LOG.replace("audio_packets 1", "audio_packets 2"), timing)
        self.assertEqual(result["frame_after_max_gap"], 12)
        self.assertEqual(result["presentation_delta_ms"], 16.667)
        self.assertEqual(result["max_audio_gap_ms"], 100)
        self.assertEqual(result["issues"], ["video_pause", "audio_pause"])

    def test_bad_input_private(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "input"
            path.write_text("H,private")
            run = subprocess.run([sys.executable, TOOLS / "soak_check.py", path, path, "--codec", "hevc"],
                                 capture_output=True)
            self.assertEqual(run.returncode, 2)
            self.assertNotIn(b"private", run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
