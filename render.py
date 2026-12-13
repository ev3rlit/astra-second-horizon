#!/usr/bin/env python3
"""Offline film runner. Only Python's standard library is needed."""

import argparse
import contextlib
import fcntl
import hashlib
import json
import os
import platform
import shutil
import struct
import subprocess as sp
import sys
import time
import wave
from fractions import Fraction
from itertools import groupby
from pathlib import Path

ROOT = Path(__file__).resolve().parent
AUDIO = ROOT / "assets" / "master.wav"
TITLE = ROOT / "assets" / "last.png"
FPS = 24
TITLE_SECONDS = 6
# Internal shot id, length in seconds, base samples per pixel.
# Take 8 is the causeway, cut between the shoreline and the mountain pass.
CUT = (
    (0, 11, 12),
    (8, 8, 16),
    (1, 10, 16),
    (2, 9, 16),
    (3, 8, 16),
    (4, 9, 16),
    (5, 9, 24),
    (6, 17, 16),
    (7, 9, 24),
)
LIVE = sum(t for _, t, _ in CUT)
DURATION = LIVE + TITLE_SECONDS
FRAMES = LIVE * FPS
KEYFRAMES = [sum(s[1] for s in CUT[:i]) for i in range(1, len(CUT) + 1)]
# Width, height, terrain/volume detail, uniform sample cap (0 = per-shot budget), CRF.
PROFILES = {
    "master": (2592, 1080, 1, 0, 12),
    "hd": (1920, 800, 1, 12, 18),
    "preview": (960, 400, 0, 4, 20),
    "stills": (1152, 480, 0, 6, 18),
}
SAMPLE_AT = (194, 90, 120, 120, 64, 137, 121, 318, 187)
# (Internal take, zero-based frame) -> minimum samples for the master.
# The narrow amber strip crosses the left edge during these two exposures.
MASTER_FRAME_SPP = {(2, 76): 256, (2, 77): 256}
HASHES = {
    TITLE: "e7b93da3885d8d453a7c77e8bd52215f7b1bde36e8b10e252b035d057842c97c",
    AUDIO: "5637e5a4c4e31f85c5d0b208684148d91a8a5549790eb9d41fe57c703764ac1d",
}


def log(message):
    print(message, flush=True)


def fail(message):
    raise RuntimeError(message)


def cpu_count():
    if sys.platform == "darwin":
        try:
            return int(sp.check_output(["sysctl", "-n", "hw.physicalcpu"], text=True))
        except (OSError, ValueError, sp.CalledProcessError):
            pass
    return len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else os.cpu_count() or 1


def path_for(profile):
    suffix = {"master": "", "hd": "-HD", "preview": "-Preview"}[profile]
    return ROOT / "exports" / ("GPT-6.3-Astra" + suffix + ".mp4")


def picture_name(shot, number):
    return f"{shot}_{number:04d}.ppm"


def header(w, h):
    return f"P6\n{w} {h}\n255\n".encode("ascii")


def complete(path, w, h):
    head = header(w, h)
    try:
        if path.stat().st_size != len(head) + w * h * 3:
            return False
        with path.open("rb") as f:
            return f.read(len(head)) == head
    except FileNotFoundError:
        return False


def sample_counts(profile):
    cap = PROFILES[profile][3]
    base = tuple(cap or spp for _, _, spp in CUT)
    if profile != "master" or "ASTRA_MASTER_SPP" not in os.environ:
        return base
    # Use editorial order here, just like --shot and the progress log.
    values = os.environ["ASTRA_MASTER_SPP"].split(",")
    if len(values) != len(CUT) or any(not v.strip().isdecimal() for v in values):
        fail("ASTRA_MASTER_SPP must contain 9 comma-separated sample counts.")
    counts = tuple(map(int, values))
    if any(not minimum <= value <= 256 for minimum, value in zip(base, counts)):
        fail(f"ASTRA_MASTER_SPP must be at least {base} and at most 256 per shot.")
    return counts


def iter_shots(profile, only=None):
    counts = sample_counts(profile)
    for index, (shot, sec, _) in enumerate(CUT, start=1):
        if only is not None and only != index:
            continue
        frame = SAMPLE_AT[index - 1]
        interval = range(frame, frame + 1) if profile == "stills" else range(sec * FPS)
        yield index, shot, interval, counts[index - 1]


def render_runs(profile, only=None):
    """Group consecutive equal budgets without changing the editorial timeline."""
    floors = MASTER_FRAME_SPP if profile == "master" else {}
    for index, shot, numbers, base in iter_shots(profile, only):
        def budget(frame):
            return max(base, floors.get((shot, frame), 0))

        for spp, run in groupby(numbers, budget):
            yield index, shot, list(run), spp


def check_assets(strict=False):
    with wave.open(str(AUDIO), "rb") as track:
        if (track.getnchannels(), track.getframerate(), track.getsampwidth(), track.getnframes()) != (
            2,
            48000,
            3,
            DURATION * 48000,
        ):
            fail("assets/master.wav must be 96 s of 48 kHz stereo 24-bit PCM.")
    png = TITLE.read_bytes()
    if png[:8] != b"\x89PNG\r\n\x1a\n" or struct.unpack(">II", png[16:24]) != PROFILES["master"][:2]:
        fail("The final card must be a 2592x1080 PNG.")
    if strict:
        for file, expected in HASHES.items():
            if hashlib.sha256(file.read_bytes()).hexdigest() != expected:
                fail(f"The original asset has changed: {file.name}")
    log(f"사운드와 타이틀 확인 완료  ·  {DURATION}초  ·  {DURATION * FPS}프레임")


def tools(build=True):
    names = ["ffmpeg", "ffprobe"] + (["make"] if build else [])
    if sys.platform == "darwin" and build:
        names += ["brew", "clang++"]
    for name in names:
        if not shutil.which(name):
            fail(f"필요한 프로그램을 찾을 수 없습니다. {name}  ·  README.md의 설치 방법을 확인하세요.")
    if sys.platform == "darwin" and build:
        for formula, header_name in (("embree", "embree4/rtcore.h"), ("libomp", "omp.h")):
            prefix = sp.run(["brew", "--prefix", formula], check=False, capture_output=True, text=True)
            if (
                prefix.returncode
                or not (Path(prefix.stdout.strip()) / "include" / header_name).is_file()
            ):
                fail(f"Homebrew에서 설치해 주세요. brew install {formula}")
    result = sp.check_output(["ffmpeg", "-v", "error", "-encoders"], text=True)
    if "libx264 " not in result or " aac " not in result:
        fail("This FFmpeg build must include libx264 and aac.")
    if build:
        sp.run(["make", "-j2", "all"], cwd=ROOT, check=True)


def status(profile, only=None):
    cache = ROOT / "work" / profile / "frames"
    w, h = PROFILES[profile][:2]
    total = ready = 0
    for index, shot, numbers, _ in iter_shots(profile, only):
        n = sum(complete(cache / picture_name(shot, i), w, h) for i in numbers)
        log(f"  {index:02}   {n:>3} / {len(numbers):3} 프레임")
        total += len(numbers)
        ready += n
    log(f"{profile}  ·  {ready} / {total}  ·  남은 원본 약 {(total - ready) * w * h * 3 / 1e9:.2f} GB")
    return ready, total


def renderer(shot):
    return ROOT / "build" / ("shore" if shot == 0 else "film")


def metal_steps():
    native = sys.platform == "darwin" and platform.machine() == "arm64"
    value = os.environ.get("ASTRA_METAL", "8" if native else "0")
    if value not in ("0", "1", "2", "4", "8"):
        fail("ASTRA_METAL must be 0, 1, 2, 4 or 8.")
    if value != "0" and not native:
        fail("Metal requires a native Apple Silicon build.")
    return value


def render_signature(profile, metal):
    # Thread count is intentionally excluded. Pixels are seeded by index, not worker.
    signature = {
        "profile": profile,
        "geometry": list(PROFILES[profile][:3]),
        "shots": [[s, len(frames), n] for _, s, frames, n in iter_shots(profile)],
        "host": [platform.system(), platform.machine(), platform.release()],
        "metal": metal,
        "binaries": {
            path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in (renderer(0), renderer(1))
        },
    }
    if profile == "master":
        signature["frame_spp_floors"] = [
            [shot, n, spp] for (shot, n), spp in sorted(MASTER_FRAME_SPP.items())
        ]
    if sys.platform == "darwin":
        signature["model"] = sp.check_output(["sysctl", "-n", "hw.model"], text=True).strip()
        signature["embree"] = str(
            Path(sp.check_output(["brew", "--prefix", "embree"], text=True).strip()).resolve().name
        )
    return signature


def guard_cache(base, signature):
    path = base / "renderer.json"
    if path.is_file() and json.loads(path.read_text(encoding="utf-8")) == signature:
        return
    # Inspect the entire cache even for --shot. A different shot must not
    # silently introduce another device, executable or volume sampling rate.
    if any((base / "frames").glob("*.ppm")):
        fail(
            f"기존 프레임과 렌더 설정이 다릅니다. {path}와 ASTRA_METAL, ASTRA_MASTER_SPP를 확인하세요. "
            f"새 버전을 만들려면 {base} 폴더 이름을 바꿔 보관하세요."
        )
    temp = path.with_suffix(".json.part")
    temp.write_text(json.dumps(signature, indent=2) + "\n", encoding="utf-8")
    temp.replace(path)


def render_frames(profile, threads, only=None):
    w, h, quality, _, _ = PROFILES[profile]
    base = ROOT / "work" / profile
    cache = base / "frames"
    cache.mkdir(parents=True, exist_ok=True)
    metal = metal_steps()
    env = dict(os.environ, ASTRA_THREADS=str(threads), OMP_NUM_THREADS=str(threads), ASTRA_METAL=metal)
    ready, total = status(profile, only)
    if ready < total:
        guard_cache(base, render_signature(profile, metal))
        log(f"대기 적분  ·  Metal {metal}× + CPU" if metal != "0" else "대기 적분  ·  CPU")
    encode_reserve = 1800000000 if profile == "master" else 1100000000
    required = (total - ready) * (w * h * 3 + 64) + (encode_reserve if only is None else 0)
    free = shutil.disk_usage(base).free
    if free < required:
        fail(f"저장 공간이 부족합니다. 약 {(required - free) / 1e9:.1f} GB가 더 필요합니다.")
    for index, shot, numbers, spp in render_runs(profile, only):
        todo = []
        for i in numbers:
            path = cache / picture_name(shot, i)
            if complete(path, w, h):
                continue
            if path.exists():
                path.rename(path.with_name(path.name + f".incomplete-{time.time_ns()}"))
            todo.append(i)
        if todo:
            log(
                f"장면 {index}/{len(CUT)}  ·  {w}×{h}  ·  기본 {spp} SPP  ·  "
                f"CPU {threads}스레드  ·  구간 {min(todo)}–{max(todo)}  ·  남은 프레임 {len(todo)}"
            )
            args = [renderer(shot), shot, w, spp, quality, min(todo), max(todo) + 1, 1, cache]
            logfile = base / f"shot-{index:02}.log"
            with logfile.open("a", encoding="utf8") as out:
                p = sp.Popen(
                    [str(a) for a in args], env=env, stdout=sp.PIPE, stderr=out, text=True, bufsize=1
                )
                last = time.monotonic()
                try:
                    for line in p.stdout:
                        if line.startswith("saved "):
                            i = int(line.split()[1])
                            if not complete(cache / picture_name(shot, i), w, h):
                                fail(f"잘못된 프레임 {i}  ·  {logfile}")
                            ready += 1
                            now = time.monotonic()
                            log(
                                f"  [{ready:4}/{total}] {100 * ready / total:5.1f}%   장면 {index}   "
                                f"{i:04}   {now - last:.1f}초"
                            )
                            last = now
                    code = p.wait()
                finally:
                    if p.poll() is None:
                        p.terminate()
                        try:
                            p.wait(10)
                        except sp.TimeoutExpired:
                            p.kill()
                            p.wait()
                if code:
                    fail(f"렌더러가 종료되었습니다. 종료 코드 {code}  ·  {logfile}")
            if not all(complete(cache / picture_name(shot, i), w, h) for i in todo):
                fail(f"누락된 프레임이 있습니다. {logfile}")
        if profile == "stills":
            path = cache / picture_name(shot, numbers[0])
            dest = ROOT / "exports" / "stills" / f"{index:02}.png"
            dest.parent.mkdir(parents=True, exist_ok=True)
            sp.run(
                [
                    "ffmpeg",
                    "-v",
                    "error",
                    "-y",
                    "-i",
                    str(path),
                    "-frames:v",
                    "1",
                    "-update",
                    "1",
                    str(dest),
                ],
                check=True,
            )
            log(dest)


def load_ppm(path, w, h):
    with path.open("rb") as f:
        expected = header(w, h)
        if f.read(len(expected)) != expected:
            fail(f"Unexpected PPM header in {path.name}")
        rgb = f.read()
    if len(rgb) != w * h * 3:
        fail(f"Incomplete frame {path.name}")
    return rgb


def fade_in(pixels, i):
    if i >= 38:
        return pixels
    x = (i + 0.33) / 38
    weight = x * x * (3 - 2 * x)
    return pixels.translate(bytes(round(c * weight) for c in range(256)))


def card(w, h):
    rgb = sp.check_output(
        [
            "ffmpeg",
            "-v",
            "error",
            "-i",
            str(TITLE),
            "-frames:v",
            "1",
            "-vf",
            f"scale={w}:{h}:flags=lanczos",
            "-pix_fmt",
            "rgb24",
            "-f",
            "rawvideo",
            "-",
        ]
    )
    if len(rgb) != w * h * 3:
        fail("Failed to read final card")
    return rgb


def frames(profile):
    cache = ROOT / "work" / profile / "frames"
    w, h = PROFILES[profile][:2]
    for index, shot, numbers, _ in iter_shots(profile):
        log(f"인코딩  ·  장면 {index}/{len(CUT)}")
        for i in numbers:
            rgb = load_ppm(cache / picture_name(shot, i), w, h)
            yield fade_in(rgb, i) if shot == 0 else rgb
    final = card(w, h)
    for _ in range(FPS * TITLE_SECONDS):
        yield final


def encode_args(profile, dest, threads):
    w, h, _, _, crf = PROFILES[profile]
    # Tag the converted frames as well as the output stream. Some FFmpeg
    # builds otherwise write unspecified primaries and transfer into the SPS.
    vf = (
        f"scale={w}:{h}:flags=lanczos+accurate_rnd+full_chroma_int:"
        "out_color_matrix=bt709:out_range=tv,setsar=1,format=yuv420p,"
        "setparams=range=limited:color_primaries=bt709:color_trc=bt709:colorspace=bt709"
    )
    params = (
        "aq-mode=3:aq-strength=0.89:deblock=-1,-1:scenecut=40:keyint=96:min-keyint=8:rc-lookahead=42"
    )
    return [
        "ffmpeg",
        "-v",
        "error",
        "-y",
        "-f",
        "rawvideo",
        "-pixel_format",
        "rgb24",
        "-video_size",
        f"{w}x{h}",
        "-framerate",
        str(FPS),
        "-i",
        "pipe:0",
        "-i",
        str(AUDIO),
        "-map",
        "0:v:0",
        "-map",
        "1:a:0",
        "-vf",
        vf,
        "-filter_threads",
        "2",
        "-c:v",
        "libx264",
        "-profile:v",
        "high",
        "-preset",
        "slow" if profile == "master" else "medium",
        "-crf",
        str(crf),
        "-threads",
        str(min(16, threads)),
        "-colorspace",
        "bt709",
        "-color_primaries",
        "bt709",
        "-color_trc",
        "bt709",
        "-color_range",
        "tv",
        "-x264-params",
        params,
        "-force_key_frames",
        ",".join(map(str, KEYFRAMES)),
        "-c:a",
        "aac",
        "-b:a",
        "320k",
        "-ar",
        "48000",
        "-movflags",
        "+faststart",
        "-map_metadata",
        "-1",
        str(dest),
    ]


def verify_timeline(video, audio, packets):
    # B frames are stored out of presentation order. A correct average FPS
    # and packet count alone do not rule out a gap followed by a duplicate.
    picture = [p for p in packets if p["stream_index"] == video["index"]]
    sound = [p for p in packets if p["stream_index"] == audio["index"]]
    if len(picture) != DURATION * FPS or not sound:
        fail("Missing video or audio packets")
    frame_ticks = 1 / (FPS * Fraction(video["time_base"]))
    for n, packet in enumerate(sorted(picture, key=lambda p: p["pts"])):
        if packet["pts"] != n * frame_ticks or packet["duration"] != frame_ticks:
            fail(f"Invalid picture timestamp at frame {n}")
    # AAC priming can precede time zero. The visible track must start at zero
    # and cover the whole film without a hole or overlap.
    end = sound[0]["pts"]
    if end > 0 or audio["start_pts"] != 0:
        fail("Audio does not start at time zero")
    for packet in sound:
        if packet["pts"] != end or packet["duration"] <= 0:
            fail(f"Audio discontinuity at timestamp {end}")
        end += packet["duration"]
    if end * Fraction(audio["time_base"]) != DURATION:
        fail("Audio and video do not end together")


def verify(path, profile):
    probe = json.loads(
        sp.check_output(
            [
                "ffprobe", "-v", "error", "-show_streams", "-show_packets",
                "-show_entries", "stream:packet=stream_index,pts,duration", "-of", "json", str(path),
            ]
        )
    )
    stream_data = probe["streams"]
    if len(stream_data) != 2:
        fail("Expected one image track and one soundtrack")
    v, a = stream_data
    if not (
        v["codec_name"] == "h264"
        and (v["width"], v["height"]) == PROFILES[profile][:2]
        and Fraction(v["avg_frame_rate"]) == FPS
        and int(v.get("nb_frames", 0)) == DURATION * FPS
        and v.get("sample_aspect_ratio") == "1:1"
        and v.get("pix_fmt") == "yuv420p"
        and v.get("color_range") == "tv"
        and all(v.get(key) == "bt709" for key in ("color_space", "color_primaries", "color_transfer"))
        and a["codec_name"] == "aac"
        and int(a["sample_rate"]) == 48000
        and a["channels"] == 2
        and all(
            s.get("start_pts") == 0 and s.get("duration_ts", 0) * Fraction(s["time_base"]) == DURATION
            for s in stream_data
        )
    ):
        fail(f"Video or audio format, color or timing check failed: {path}")
    try:
        verify_timeline(v, a, probe["packets"])
    except KeyError as exc:
        fail(f"Missing packet metadata: {exc}")
    sp.run(
        ["ffmpeg", "-v", "error", "-xerror", "-i", str(path), "-map", "0", "-f", "null", "-"],
        check=True,
    )


def encode(profile, threads):
    ready, total = status(profile)
    if ready != total:
        fail(f"아직 {total - ready}프레임이 남았습니다.")
    dest = path_for(profile)
    dest.parent.mkdir(parents=True, exist_ok=True)
    temp = dest.with_suffix(".part.mp4")
    p = sp.Popen(encode_args(profile, temp, threads), stdin=sp.PIPE)
    try:
        for rgb in frames(profile):
            p.stdin.write(rgb)
        p.stdin.close()
        if p.wait():
            fail("FFmpeg encoding failed")
    finally:
        if p.poll() is None:
            p.terminate()
            p.wait()
    log("영상과 음향의 길이, 프레임 수, 전체 디코딩을 확인합니다.")
    verify(temp, profile)
    temp.replace(dest)
    log(f"완료  ·  {dest}")


@contextlib.contextmanager
def single_process():
    folder = ROOT / "work"
    folder.mkdir(exist_ok=True)
    with (folder / "render.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            fail("같은 폴더에서 다른 렌더 작업이 진행 중입니다.")
        yield


def main(argv=None):
    ap = argparse.ArgumentParser(description="Astra — The Second Horizon")
    ap.add_argument(
        "action", choices=["check", "status", "verify", "encode", *PROFILES], nargs="?", default="check"
    )
    ap.add_argument(
        "--profile",
        choices=["master", "hd", "preview"],
        default="master",
        help="output to inspect or encode",
    )
    ap.add_argument("--threads", type=int, default=cpu_count(), help="CPU worker threads")
    ap.add_argument(
        "--shot", type=int, choices=range(1, len(CUT) + 1), help="one shot in editorial order"
    )
    ap.add_argument("--frames-only", action="store_true")
    args = ap.parse_args(argv)
    if not 1 <= args.threads <= 1024:
        ap.error("--threads must be positive and at most 1024")
    if args.action in ("encode", "check", "verify") and (args.shot or args.frames_only):
        ap.error("only a render command accepts --shot or --frames-only")
    if args.action == "status":
        status(args.profile, args.shot)
        return
    if args.action == "verify":
        verify(path_for(args.profile), args.profile)
        log("재생 검증 완료")
        return
    with single_process():
        check_assets(strict=args.action == "check")
        tools(build=args.action != "encode")
        if args.action == "check":
            sample_counts("master")
            head = dict(os.environ, ASTRA_THREADS=str(args.threads), ASTRA_METAL=metal_steps())
            for sample in (0, 1):
                sp.run([str(renderer(sample)), "--check"], env=head, check=True)
            log(
                f"{platform.system()} {platform.machine()}  ·  CPU {args.threads}스레드  ·  "
                f"여유 공간 {shutil.disk_usage(ROOT).free / 1e9:.1f} GB"
            )
            log("빌드 및 실행 준비 확인 완료")
        elif args.action == "encode":
            encode(args.profile, args.threads)
        else:
            render_frames(args.action, args.threads, args.shot)
            if args.action != "stills" and not args.frames_only and args.shot is None:
                encode(args.action, args.threads)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit("중단했습니다. 완료된 프레임은 보존됩니다.")
    except (RuntimeError, OSError, ValueError, sp.CalledProcessError, wave.Error) as exc:
        sys.exit(f"오류  ·  {exc}")
