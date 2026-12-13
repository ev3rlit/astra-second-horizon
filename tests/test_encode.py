"""Color signaling is checked on the encoded stream, after the RGB conversion."""

import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import render


class MovieColor(unittest.TestCase):
    @unittest.skipUnless(shutil.which("ffmpeg") and shutil.which("ffprobe"), "Requires FFmpeg")
    def test_real_encoder_signals_rec709(self):
        # FFmpeg can accept all three output flags but drop two in the H.264 SPS.
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "color.mp4"
            w, h = render.PROFILES["preview"][:2]
            cmd = render.encode_args("preview", path, 2)
            cmd[-1:-1] = ["-frames:v", "2", "-t", str(2 / render.FPS)]
            subprocess.run(cmd, input=b"\x14\x43\x55" * (w * h * 2), check=True)
            video = json.loads(subprocess.check_output([
                "ffprobe", "-v", "error", "-select_streams", "v", "-show_streams", "-of", "json", str(path)
            ]))["streams"][0]
            self.assertEqual(video["nb_frames"], "2")
            self.assertEqual(video["color_range"], "tv")
            for key in ("color_space", "color_primaries", "color_transfer"):
                self.assertEqual(video.get(key), "bt709")

    def test_verifier_rejects_missing_color_tags(self):
        video = dict(
            codec_name="h264", width=2592, height=1080, avg_frame_rate="24/1", nb_frames="2304",
            sample_aspect_ratio="1:1", pix_fmt="yuv420p", color_range="tv", duration="96.0",
            color_space="bt709", color_transfer="bt709", color_primaries="bt709",
        )
        audio = dict(codec_name="aac", sample_rate="48000", channels=2, duration="96.0")
        for key in ("color_space", "color_transfer", "color_primaries", "color_range"):
            incomplete = video.copy()
            del incomplete[key]
            data = json.dumps({"streams": [incomplete, audio]})
            with self.subTest(key=key), patch.object(render.sp, "check_output", return_value=data):
                with self.assertRaises(RuntimeError):
                    render.verify(Path("incomplete.mp4"), "master")


class PacketTimeline(unittest.TestCase):
    def setUp(self):
        self.video = dict(index=0, time_base="1/12288")
        self.audio = dict(index=1, time_base="1/48000", start_pts=0)
        self.frames = [dict(stream_index=0, pts=i * 512, duration=512) for i in range(2304)]
        self.samples = [dict(stream_index=1, pts=i * 1024, duration=1024) for i in range(-1, 4500)]

    def check(self):
        render.verify_timeline(self.video, self.audio, self.frames + self.samples)

    def test_b_frames_and_aac_priming(self):
        self.frames[1], self.frames[2] = self.frames[2], self.frames[1]
        self.check()

    def test_duplicate_picture_timestamp_despite_full_frame_count(self):
        self.frames[2160]["pts"] = self.frames[2159]["pts"]
        with self.assertRaisesRegex(RuntimeError, "frame 2160"):
            self.check()

    def test_gap_or_overlap_in_sound(self):
        for offset in (-1, 1):
            with self.subTest(offset=offset), self.assertRaisesRegex(RuntimeError, "discontinuity"):
                self.samples[234]["pts"] = 233 * 1024 + offset
                self.check()

    def test_missing_tail_sample(self):
        self.samples[-1]["duration"] -= 1
        with self.assertRaisesRegex(RuntimeError, "end together"):
            self.check()
