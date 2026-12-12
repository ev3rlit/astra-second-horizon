"""Fast checks for the release and timeline. No scene rendering is performed."""

import contextlib
import hashlib
import io
import os
import re
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import render


class Project(unittest.TestCase):
    def test_prompt_is_verbatim(self):
        readme = (render.ROOT / "README.md").read_bytes()
        blocks = re.findall(rb"^```text\n(.*?)^```$", readme, re.MULTILINE | re.DOTALL)
        self.assertEqual(len(blocks), 1)
        self.assertEqual(
            hashlib.sha256(blocks[0]).hexdigest(),
            "5d9de09151a2df4b38765ff4f7ee0cc220994f11aeaab8027dd46e7d411439c1",
        )

    def test_assets_and_launcher(self):
        self.assertTrue(os.access(render.ROOT / "Astra.command", os.X_OK))
        with contextlib.redirect_stdout(io.StringIO()):
            render.check_assets(strict=True)

    def test_editorial_order_and_durations(self):
        header = (render.ROOT / "src/common/base.h").read_text(encoding="utf-8")
        durations = re.search(r"float duration\[\] = \{(.*?)\};", header).group(1)
        seconds = [int(value) for value in durations.split(",")]
        self.assertEqual([s for s, _, _ in render.CUT], [0, 8, 1, 2, 3, 4, 5, 6, 7])
        for shot, duration, _ in render.CUT:
            self.assertEqual(seconds[shot], duration)
        self.assertEqual(render.KEYFRAMES, [11, 19, 29, 38, 46, 55, 64, 81, 90])
        self.assertEqual(render.FRAMES, 2160)
        self.assertEqual(render.FPS * render.DURATION, 2304)

    def test_profiles_match_renderer(self):
        for profile, (w, h, *_) in render.PROFILES.items():
            self.assertEqual(w * 5, h * 12)
            self.assertEqual((w % 2, h % 2), (0, 0))
            for index, shot, numbers, _ in render.iter_shots(profile):
                self.assertEqual(shot, render.CUT[index - 1][0])
                self.assertIn(render.SAMPLE_AT[index - 1], numbers)
                self.assertLess(numbers[-1], render.CUT[index - 1][1] * render.FPS)
                if profile == "stills":
                    self.assertEqual(len(numbers), 1)
        self.assertEqual(list(render.iter_shots("master", 2)), [(2, 8, range(192), 16)])

    def test_final_card_and_opening_fade(self):
        with (
            patch.object(render, "load_ppm", return_value=b"\xff\xff\xff") as load,
            patch.object(render, "card", return_value=b"end") as card,
            contextlib.redirect_stdout(io.StringIO()),
        ):
            stream = list(render.frames("master"))
        self.assertEqual(len(stream), 2304)
        self.assertEqual(load.call_count, 2160)
        self.assertEqual(load.call_args_list[264][0][0].name, "8_0000.ppm")
        self.assertEqual(load.call_args_list[-1][0][0].name, "7_0215.ppm")
        self.assertEqual(stream[0], b"\x00" * 3)
        self.assertEqual(stream[:39], sorted(stream[:39]))
        self.assertEqual(stream[38:2160], [b"\xff" * 3] * (2160 - 38))
        card.assert_called_once_with(2592, 1080)
        self.assertEqual(stream[2160:], [b"end"] * 144)

    def test_cache_header_and_payload(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "0_0000.ppm"
            self.assertFalse(render.complete(path, 2, 1))
            path.write_bytes(render.header(2, 1) + b"12345")
            self.assertFalse(render.complete(path, 2, 1))
            with self.assertRaises(RuntimeError):
                render.load_ppm(path, 2, 1)
            path.write_bytes(render.header(1, 2) + b"123456")
            self.assertFalse(render.complete(path, 2, 1))
            path.write_bytes(render.header(2, 1) + b"123456")
            self.assertTrue(render.complete(path, 2, 1))
            self.assertEqual(render.load_ppm(path, 2, 1), b"123456")

    def test_resume_skips_existing_shot_and_ignores_partial_files(self):
        with (
            tempfile.TemporaryDirectory() as tmp,
            patch.object(render, "ROOT", Path(tmp)),
            patch.dict(render.PROFILES, {"master": (2, 1, 1, 0, 16)}),
            patch.object(render.sp, "Popen") as process,
            contextlib.redirect_stdout(io.StringIO()),
        ):
            cache = Path(tmp) / "work/master/frames"
            cache.mkdir(parents=True)
            for i in range(192):
                (cache / render.picture_name(8, i)).write_bytes(render.header(2, 1) + b"123456")
            render.render_frames("master", 2, only=2)
            process.assert_not_called()
            tail = cache / "8_0191.ppm"
            tail.rename(tail.with_suffix(".ppm.part"))
            self.assertEqual(render.status("master", only=2), (191, 192))
            with self.assertRaises(RuntimeError):
                render.encode("master", 2)
            process.assert_not_called()

    def test_lock_released_on_interrupt(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(render, "ROOT", Path(tmp)):
            with self.assertRaises(KeyboardInterrupt), render.single_process():
                with self.assertRaises(RuntimeError), render.single_process():
                    self.fail("Acquired the same lock twice")
                raise KeyboardInterrupt
            with render.single_process():
                pass

    def test_mac_core_count(self):
        with (
            patch.object(render.sys, "platform", "darwin"),
            patch.object(render.sp, "check_output", return_value="10\n") as cpu,
        ):
            self.assertEqual(render.cpu_count(), 10)
            cpu.assert_called_once_with(["sysctl", "-n", "hw.physicalcpu"], text=True)


if __name__ == "__main__":
    unittest.main()
