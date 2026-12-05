#!/usr/bin/env python3
"""Replay controller metadata entry through the native OpenXR loader."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer

app, runtime, inspect, source, output = (Path(arg).resolve() for arg in sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)


def check(condition, message):
    if not condition:
        raise AssertionError(message)
    print("PASS " + message, flush=True)


with tempfile.TemporaryDirectory(prefix="dome-xr-meta-") as home:
    root = Path(home)
    manifest = root / "runtime.json"
    manifest.write_text(json.dumps({"file_format_version": "1.0.0", "runtime": {"library_path": str(runtime)}}))
    environment = {**hardware_environment(), "HOME": home, "XR_RUNTIME_JSON": str(manifest)}
    for kind in ("CACHE", "CONFIG", "DATA", "RUNTIME", "STATE"):
        directory = root / kind.lower()
        directory.mkdir(mode=0o700)
        variable = "XDG_RUNTIME_DIR" if kind == "RUNTIME" else f"XDG_{kind}_HOME"
        environment[variable] = str(directory)

    def scene(path):
        return json.loads(subprocess.check_output([inspect, path], env=environment))

    original = scene(source)
    for mode in ("accept", "cancel", "focus"):
        report = output / f"{mode}.json"
        saved = output / f"{mode}.dsculpt"
        log_path = output / f"{mode}.log"
        env = {**environment, "DOME_XR_FIXTURE_VRM_METADATA": mode, "DOME_XR_FIXTURE_REPORT": str(report)}
        with log_path.open("w") as log:
            result = subprocess.run([app, "--xr", "--open", source, "--frames", "100", "--save", saved],
                                    env=env, stdout=log, stderr=subprocess.STDOUT, timeout=160)
        check(result.returncode == 0, f"{mode} native OpenXR client exits cleanly")
        rendered = json.loads(report.read_text())
        check(hardware_renderer(rendered) and rendered["acquires"] > 0 and
              rendered["acquires"] == rendered["image_waits"] == rendered["releases"],
              f"{mode} hardware stereo image ownership balances")
        images = rendered["vrm_metadata_images"]
        check(all(images["40"][eye]["opaque"] > images["6"][eye]["opaque"] + 2000 and
                  images["40"][eye]["hash"] != images["36"][eye]["hash"] for eye in ("0", "1")),
              f"{mode} the keyboard differs from the metadata page and is visible in both eyes")
        actual = scene(saved)
        if mode == "accept":
            check(actual["payload"] == original and len(actual["meta_edits"]) == 1 and
                  actual["meta_edits"][0]["metadata"]["name"] == "xr 月",
                  "Controller aim and trigger enter Unicode and publish only the metadata overlay")
        else:
            check(actual == original, f"{mode} preserves the original scene through shutdown Save")
        if mode == "focus":
            check(rendered["focus_losses"] >= 1, "The runtime actually removed headset focus during entry")
