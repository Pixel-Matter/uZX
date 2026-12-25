#!/usr/bin/env python3
"""Draw the Player's screenshots off screen, capture Studio's three illustrations with Peekaboo, then update their marked sections."""

import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import plistlib
import re
import shutil
import struct
import subprocess
import tempfile
import time
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
EXAMPLE = ROOT / "tests/fixtures/Guide demo.uzx"  # written by scripts/make_guide_fixture.py
TRACK = "Lead"  # the example's first track, whose first clip and devices the figures show
FIGURES = {
    "studio-layout": ("Studio layout with a PSG clip open in the clip editor", "The tracks are at the top, the clip editor with the open clip under them, and the track's devices at the bottom."),
    "studio-psg-editor": ("PSG parameter editor", "Choose a register parameter in the list to inspect its values against the editor's grid."),
    "studio-devices": ("Studio track device chain", "Track Devices show the selected track's devices, including the AY chip emulator."),
}
# Studio is in development and has a guide of its own, apart from the Player's
GUIDES = {
    ROOT / "docs/studio-guide.md": ("studio-layout", "studio-psg-editor", "studio-devices"),
}
# docs/images/screenshots, as src/gui/main/Documents.test.cpp names them; its cover.png is not a screenshot
SCREENSHOTS = ("player-window", "viz-mode", "whole-tune", "turbo-sound", "window-parts", "loop-strip", "ay-chip",
               "frame-hover", "tuning-and-key", "tempo-inspector", "tuning-tables")


def update_guide(text, names):
    for name in names:
        alt, caption = FIGURES[name]
        start, end = f"<!-- guide-figure:{name} -->", f"<!-- /guide-figure:{name} -->"
        pattern = re.escape(start) + r".*?" + re.escape(end)
        if len(re.findall(pattern, text, flags=re.DOTALL)) != 1:
            raise ValueError(f"Expected exactly one complete illustration marker for {name}")
        block = f"{start}\n![{alt}](images/user-guide/{name}.png)\n\n{caption}\n{end}"
        text = re.sub(pattern, lambda _: block, text, flags=re.DOTALL)
    return text


def png_size(path):
    header = path.read_bytes()[:24]
    if len(header) != 24 or header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR":
        raise ValueError(f"Not a PNG screenshot: {path}")
    size = struct.unpack(">II", header[16:24])
    if min(size) < 100:
        raise ValueError(f"Screenshot is too small: {path}: {size}")
    return size


def peek(*args, required=True):
    result = subprocess.run(
        [str(ROOT / "scripts/peekaboo.sh"), *map(str, args), "--json"],
        capture_output=True, text=True, timeout=35,
    )
    try:
        data = json.loads(result.stdout)
    except json.JSONDecodeError as error:
        raise RuntimeError(result.stderr or result.stdout or "Peekaboo returned no JSON") from error
    if required and (result.returncode or not data.get("success")):
        raise RuntimeError(f"Peekaboo {' '.join(map(str, args[:2]))}: {data.get('error', data)}")
    return data


def wait_window(pid, title=None):
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        result = peek("window", "list", "--pid", pid, required=False)
        for window in (result.get("data") or {}).get("windows", []):
            if window.get("is_on_screen") and (title is None or window.get("window_title") == title):
                return window
        time.sleep(0.2)
    raise RuntimeError(f"Window did not become ready: PID {pid}, title {title!r}")


def resize(pid, window, width, height):
    return peek("window", "set-bounds", "--pid", pid, "--window-id", window,
                "--x", 60, "--y", 90, "--width", width, "--height", height)


def observe(pid, window, path, roi=None):
    args = ["see", "--pid", pid, "--window-id", window, "--path", path, "--fresh"]
    if roi:
        args.extend(("--roi", ",".join(map(str, roi))))
    result = peek(*args)
    png_size(path)
    return result["data"]


def element(scene, label, role=None):
    matches = [e for e in scene["ui_elements"] if e.get("label") == label and (role is None or e.get("role") == role)]
    if len(matches) != 1:
        raise RuntimeError(f"Expected one visible control named {label!r}, found {len(matches)}")
    return matches[0]


def click_at(pid, window, scene, x, y, double=False):
    peek("app", "focus", "--pid", pid, "--foreground")
    # Native clicks fire JUCE's listBoxItemClicked; AXPress only changes row selection.
    peek("click", "--pid", pid, "--window-id", window, "--snapshot", scene["snapshot_id"],
         "--at", f"{round(x)},{round(y)}", "--foreground", *(("--double",) if double else ()))


def menu(pid, path):
    peek("menu", "click", "--pid", pid, "--path", path)


def replace_bytes(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    mode = path.stat().st_mode & 0o777 if path.exists() else 0o600
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        temporary = Path(stream.name)
        stream.write(data)
    try:
        temporary.chmod(mode)
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


@contextmanager
def demo_startup(settings, project):
    backup = settings.with_suffix(settings.suffix + ".guide-backup")
    if backup.exists():
        raise RuntimeError(f"Restore the previous capture's settings backup before continuing: {backup}")
    original = settings.read_bytes() if settings.exists() else None
    properties = ET.fromstring(original) if original is not None else ET.Element("PROPERTIES")
    recent = properties.find("VALUE[@name='recentEdits']")
    if recent is None:
        recent = ET.SubElement(properties, "VALUE", {"name": "recentEdits"})
    recent.set("val", str(project))
    for volume in properties.findall("VALUE[@name='masterVolumeDb']"):
        properties.remove(volume)  # figures show the default level, not the user's
    if original is not None:
        replace_bytes(backup, original)
    try:
        replace_bytes(settings, ET.tostring(properties, encoding="utf-8", xml_declaration=True))
        yield
    finally:
        if original is None:
            settings.unlink(missing_ok=True)
        else:
            replace_bytes(settings, original)
        backup.unlink(missing_ok=True)


@contextmanager
def application(build, target, work, example):
    name = "μZX Studio"
    bundle = build / f"src/{target}_artefacts/Debug/{name}.app"
    info = plistlib.loads((bundle / "Contents/Info.plist").read_bytes())
    project_dir = work / target
    project_dir.mkdir()
    project = project_dir / example.name
    shutil.copyfile(example, project)
    command = [str(bundle / "Contents/MacOS" / info["CFBundleExecutable"])]
    settings = Path.home() / f"Library/Application Support/{name}/{name}.settings"
    with demo_startup(settings, project), (work / f"{target}.log").open("w") as log:
        process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
        try:
            window = wait_window(process.pid, project.stem)
            yield process.pid, window["window_id"]
        finally:
            if process.poll() is None:
                try:
                    peek("app", "quit", "--pid", process.pid, required=False)
                    process.wait(timeout=3)
                except (OSError, RuntimeError, subprocess.SubprocessError):
                    # These processes belong to this run and only the scratch project is edited.
                    process.terminate()
                    process.wait(timeout=5)
            print(f"Closed {target} capture session", flush=True)


def capture_figures(build, work):
    with application(build, "uZX", work, EXAMPLE) as (pid, window):
        resize(pid, window, 1360, 800)  # Studio's transport bar needs 1324 points to show whole
        menu(pid, "View > Zoom > Zoom to Project")
        scene = observe(pid, window, work / "studio-before.png")
        track = element(scene, TRACK, "textField")
        origin = scene["coordinate_context"]["logical_bounds"][0]
        b = track["bounds"]
        # shortcut: 90 points right of the track's name is inside the clip, past the piano keys column
        # (40 points wide, NoteLanes.cpp); update it if that column widens. The clip's header is level with
        # the track's name: a double-click on it selects the clip and opens it in the clip editor.
        click_at(pid, window, scene, b["x"] + b["width"] + 90 - origin[0], b["y"] + b["height"] / 2 - origin[1],
                 double=True)
        scene = observe(pid, window, work / "studio-opened.png")
        # JUCE exposes painted list items as Row N, not their visible parameter names.
        b = element(scene, "Row 1")["bounds"]
        click_at(pid, window, scene, b["x"] + b["width"] / 2 - origin[0], b["y"] + b["height"] / 2 - origin[1])
        scene = observe(pid, window, work / "studio-layout.png")
        width, height = scene["coordinate_context"]["delivered_image_size"]
        # The clip editor starts 4 points above its close button (Space::inset, ClipEditorPanel.cpp) and ends
        # at Track Devices, the window's bottom 300 points (EditStackLayout::devicesHeight).
        top = round(element(scene, "Close Clip Editor", "button")["bounds"]["y"] - origin[1] - 4)
        devices = height - 300
        observe(pid, window, work / "studio-psg-editor.png", (0, top, width, devices - top))
        scene = observe(pid, window, work / "studio-before-devices.png")
        b = element(scene, TRACK, "textField")["bounds"]
        click_at(pid, window, scene, b["x"] + b["width"] / 2 - origin[0], b["y"] + 90 - origin[1])
        # shortcut: the demo has one AY device; widen the crop when adding more devices.
        scene = observe(pid, window, work / "studio-devices.png", (0, devices, min(width, 360), 300))
        element(scene, "AY", "button")
        print("Captured Studio layout, PSG editor, and track devices", flush=True)



def take_screenshots(build, work):
    """The Player playing its demo tunes, drawn off screen by uZXTests: no desktop, and none of the user's settings."""
    tests = build / "src/uZXTests_artefacts/Debug/uZXTests"
    if not tests.exists():
        raise RuntimeError(f"Build uZXTests first: cmake --build {build} --target uZXTests --parallel")
    with (work / "uZXTests.log").open("w") as log:
        subprocess.run([str(tests), "Documents"], env=os.environ | {"UZX_SCREENSHOTS": str(work)},
                       stdout=log, stderr=subprocess.STDOUT, timeout=120, check=True)
    for name in SCREENSHOTS:
        png_size(work / f"{name}.png")
    destination = ROOT / "docs/images/screenshots"
    destination.mkdir(parents=True, exist_ok=True)
    for name in SCREENSHOTS:
        (work / f"{name}.png").replace(destination / f"{name}.png")
    print(f"Updated docs/images/screenshots with {len(SCREENSHOTS)} screenshots", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build", help="CMake Debug build containing uZX and uZXTests")
    parser.add_argument("--screenshots", action="store_true", help="only draw docs/images/screenshots, which needs no desktop")
    args = parser.parse_args()
    build = args.build_dir.resolve()
    cache = ROOT / ".cache"
    cache.mkdir(exist_ok=True)
    if args.screenshots:
        with tempfile.TemporaryDirectory(prefix="guide-screenshots-", dir=cache) as temporary:
            take_screenshots(build, Path(temporary))
        return
    originals = {path: path.read_text() for path in GUIDES}
    updated = {path: update_guide(text, GUIDES[path]) for path, text in originals.items()}
    if not (build / "src/uZX_artefacts/Debug/μZX Studio.app/Contents/Info.plist").exists():
        parser.error(f"Build uZX first: cmake --build {build} --target uZX --parallel")
    apps = peek("app", "list")["data"]["apps"]
    if any(a.get("bundle_id") == "org.pixelmatter.uZX" for a in apps):
        parser.error("Close Studio first; capture must not touch an existing session.")
    with tempfile.TemporaryDirectory(prefix="guide-figures-", dir=cache) as temporary:
        work = Path(temporary)
        take_screenshots(build, work)
        capture_figures(build, work)
        for name in FIGURES:
            png_size(work / f"{name}.png")
        if any(path.read_text() != text for path, text in originals.items()):
            raise RuntimeError("A guide changed during capture; leaving the guides' text untouched")
        destination = ROOT / "docs/images/user-guide"
        destination.mkdir(parents=True, exist_ok=True)
        for name in FIGURES:
            (work / f"{name}.png").replace(destination / f"{name}.png")
        for path, text in updated.items():
            replacement = work / path.name
            replacement.write_text(text)
            replacement.replace(path)
    print("Updated docs/studio-guide.md with three illustrations", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(str(error))
