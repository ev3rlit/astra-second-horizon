"""The frame cache must survive interruptions without mixing two renderers."""

import contextlib
import io
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import render


class RenderCache(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.root = Path(workspace.name)
        self.base = self.root / "work" / "master"
        (self.base / "frames").mkdir(parents=True)
        (self.root / "build").mkdir()
        for binary in ("film", "shore"):
            (self.root / "build" / binary).write_bytes(binary.encode("ascii"))
        self.frame = self.base / "frames" / "8_0000.ppm"
        self.manifest = self.base / "renderer.json"
        for setting in (patch.object(render, "ROOT", self.root), patch.object(render.sys, "platform", "linux")):
            setting.start()
            self.addCleanup(setting.stop)

    def test_resume_does_not_rewrite_complete_frames(self):
        config = render.render_signature("master", "4")
        render.guard_cache(self.base, config)
        self.frame.write_bytes(b"preserved")
        render.guard_cache(self.base, render.render_signature("master", "4"))
        self.assertEqual(json.loads(self.manifest.read_text()), config)
        self.assertEqual(self.frame.read_bytes(), b"preserved")
        self.assertFalse(self.manifest.with_suffix(".json.part").exists())

    def test_new_binary_or_different_step_cannot_be_mixed_across_shots(self):
        config = render.render_signature("master", "4")
        render.guard_cache(self.base, config)
        self.frame.write_bytes(b"preserved")
        with self.assertRaises(RuntimeError):
            render.guard_cache(self.base, render.render_signature("master", "8"))
        render.renderer(0).write_bytes(b"new-shore")
        with self.assertRaises(RuntimeError):
            render.guard_cache(self.base, render.render_signature("master", "4"))
        self.assertEqual(self.frame.read_bytes(), b"preserved")
        self.assertEqual(json.loads(self.manifest.read_text()), config)

    def test_unknown_frames_are_not_relabelled(self):
        self.frame.write_bytes(b"unknown")
        with self.assertRaises(RuntimeError):
            render.guard_cache(self.base, render.render_signature("master", "0"))
        self.assertFalse(self.manifest.exists())
        self.assertEqual(self.frame.read_bytes(), b"unknown")

    def test_partial_write_allows_clean_start(self):
        self.frame.with_suffix(".ppm.part").write_bytes(b"partial")
        render.guard_cache(self.base, render.render_signature("master", "0"))
        render.guard_cache(self.base, render.render_signature("master", "4"))
        self.assertEqual(json.loads(self.manifest.read_text())["metal"], "4")

    def test_incompatible_or_invalid_backend_does_not_fall_back_silently(self):
        for value in ("1", "9", "auto"):
            with patch.dict(os.environ, ASTRA_METAL=value), self.assertRaises(RuntimeError):
                render.metal_steps()
        with patch.dict(os.environ, ASTRA_METAL="0"):
            self.assertEqual(render.metal_steps(), "0")

    def test_metal_is_available_on_native_apple_silicon(self):
        with (
            patch.object(render.sys, "platform", "darwin"),
            patch.object(render.platform, "machine", return_value="arm64"),
            patch.dict(os.environ, ASTRA_METAL="8"),
        ):
            self.assertEqual(render.metal_steps(), "8")

    def test_master_sample_counts_are_in_editorial_order(self):
        values = (48, 40, 32, 48, 32, 48, 64, 56, 72)
        with patch.dict(os.environ, ASTRA_MASTER_SPP=",".join(map(str, values))):
            self.assertEqual(list(render.iter_shots("master", 2)), [(2, 8, range(192), 40)])
            self.assertEqual(tuple(n for *_, n in render.iter_shots("master")), values)
            for profile in ("preview", "stills", "hd"):
                self.assertEqual(set(render.sample_counts(profile)), {render.PROFILES[profile][3]})

    def test_master_sample_counts_cannot_lower_the_budget(self):
        for counts in ("", "16", "12,16,16,16,16,16,24,16,23", "12,16,16,16,16,16,24,16,257",
                       "12,16,16,16,16,16,24,16,abc"):
            with self.subTest(counts=counts), patch.dict(os.environ, ASTRA_MASTER_SPP=counts):
                with self.assertRaises(RuntimeError):
                    render.sample_counts("master")

    def test_new_master_sample_count_requires_separate_cache(self):
        with patch.dict(os.environ, ASTRA_MASTER_SPP="24,32,32,32,32,32,48,32,48"):
            config = render.render_signature("master", "8")
            render.guard_cache(self.base, config)
            self.frame.write_bytes(b"original")
            os.environ["ASTRA_MASTER_SPP"] = "24,32,32,32,32,32,48,32,72"
            with self.assertRaises(RuntimeError):
                render.guard_cache(self.base, render.render_signature("master", "8"))
        self.assertEqual(self.frame.read_bytes(), b"original")
        self.assertEqual(json.loads(self.manifest.read_text()), config)

    def test_render_runs_do_not_change_edit_order_or_other_profiles(self):
        with patch.dict(os.environ, ASTRA_MASTER_SPP="48,48,48,88,48,48,72,88,72"):
            for profile in render.PROFILES:
                timeline = [(i, s, n, rate) for i, s, ns, rate in render.iter_shots(profile) for n in ns]
                actual = [(i, s, n, rate) for i, s, ns, rate in render.render_runs(profile) for n in ns]
                if profile == "master":
                    self.assertEqual(timeline[772:774], [(4, 2, 76, 88), (4, 2, 77, 88)])
                    timeline[772:774] = [(4, 2, 76, 256), (4, 2, 77, 256)]
                self.assertEqual(actual, timeline)

    def test_high_base_rate_needs_only_one_process(self):
        with patch.dict(os.environ, ASTRA_MASTER_SPP="48,48,48,256,48,48,72,88,72"):
            self.assertEqual(list(render.render_runs("master", 4)), [(4, 2, list(range(216)), 256)])

    def test_frame_sample_change_rejects_cached_master_only(self):
        master = render.render_signature("master", "0")
        preview = render.render_signature("preview", "0")
        self.assertEqual(master["frame_spp_floors"], [[2, 76, 256], [2, 77, 256]])
        render.guard_cache(self.base, master)
        self.frame.write_bytes(b"preserved")
        with patch.dict(render.MASTER_FRAME_SPP, {(2, 77): 128}):
            with self.assertRaises(RuntimeError):
                render.guard_cache(self.base, render.render_signature("master", "0"))
            self.assertEqual(render.render_signature("preview", "0"), preview)
        self.assertEqual(self.frame.read_bytes(), b"preserved")

    def test_resume_dispatches_only_missing_frames_at_their_own_budget(self):
        def simulate(args, **kwargs):
            _, shot, _, spp, _, first, end, _, directory = args
            calls.append((int(shot), int(spp), int(first), int(end)))
            saved = []
            for n in range(int(first), int(end)):
                p = Path(directory) / render.picture_name(int(shot), n)
                if not p.exists():
                    p.write_bytes(pixel)
                    saved.append(f"saved {n}\n")
            proc = Mock(stdout=saved)
            proc.poll.return_value = proc.wait.return_value = 0
            return proc

        calls = []
        pixel = render.header(1, 1) + b"RGB"
        with (
            patch.dict(os.environ, ASTRA_METAL="0", ASTRA_MASTER_SPP="48,48,48,88,48,48,72,88,72"),
            patch.dict(render.PROFILES, master=(1, 1, 1, 0, 12)),
            patch.object(render.sp, "Popen", side_effect=simulate),
            contextlib.redirect_stdout(io.StringIO()),
        ):
            render.guard_cache(self.base, render.render_signature("master", "0"))
            original = self.base / "frames" / "2_0076.ppm"
            original.write_bytes(render.header(1, 1) + b"old")
            render.render_frames("master", 2, only=4)
            render.render_frames("master", 2, only=4)
        self.assertEqual(calls, [(2, 88, 0, 76), (2, 256, 77, 78), (2, 88, 78, 216)])
        self.assertTrue(original.read_bytes().endswith(b"old"))
        self.assertEqual((original.parent / "2_0077.ppm").read_bytes(), pixel)


if __name__ == "__main__":
    unittest.main()
