#!/usr/bin/env python3
"""Optional sources for recomposing the music. The film itself is offline."""

import hashlib
import json
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from time import sleep
from urllib.parse import quote
from urllib.request import urlopen

BASE = Path(__file__).resolve().parent
CATALOG = json.loads((BASE / "samples.json").read_text(encoding="utf-8"))
REMOTE = "https://raw.githubusercontent.com/sgossner/VSCO-2-CE/" + CATALOG["commit"] + "/"


def fetch(entry):
    name, asset = entry
    if Path(name).name != name or not name.endswith(".wav"):
        raise ValueError(f"Invalid instrument file {name}")
    target = BASE / "vs" / name
    if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest() == asset["sha256"]:
        return
    url = REMOTE + quote(asset["path"])
    for attempt in range(3):
        try:
            with urlopen(url, timeout=60) as response:
                raw = response.read()
            if hashlib.sha256(raw).hexdigest() != asset["sha256"]:
                raise ValueError("Unexpected sample data for " + name)
            stage = target.with_suffix(".part")
            stage.write_bytes(raw)
            os.replace(stage, target)
            return
        except OSError:
            if attempt == 2:
                raise
            sleep(1 + attempt)


if __name__ == "__main__":
    (BASE / "vs").mkdir(exist_ok=True)
    rows = CATALOG["samples"].items()
    with ThreadPoolExecutor(max_workers=4) as pool:
        for i, _ in enumerate(pool.map(fetch, rows), 1):
            if i % 10 == 0 or i == len(rows):
                print(f"{i} / {len(rows)} samples checked", flush=True)
