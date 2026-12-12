#!/usr/bin/env python3
"""Export the PlatformIO project as a flat Wokwi web project."""

from __future__ import annotations

import json
import re
import shutil
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "wokwi-web"
LIBRARIES = (
    "OneWire",
    "DallasTemperature",
    "DHT sensor library",
    "Adafruit Unified Sensor",
    "LiquidCrystal I2C",
)
LOCAL_INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.MULTILINE)
INCLUDE_LINE = re.compile(r'^\s*#\s*include\s*[<"][^>]+[>"]\s*$', re.MULTILINE)
HEADERS_IN_ORDER = (
    "config.h",
    "sensors.h",
    "controller.h",
    "alarm.h",
    "display.h",
    "logger.h",
)
SOURCES_IN_ORDER = (
    "sensors.cpp",
    "controller.cpp",
    "alarm.cpp",
    "display.cpp",
    "logger.cpp",
    "main.cpp",
)


def flatten_source(path: Path) -> str:
    """Remove file-level includes and guards before combining source into one sketch."""
    text = path.read_text(encoding="utf-8")
    text = INCLUDE_LINE.sub("", text)
    text = re.sub(r"^\s*#\s*pragma\s+once\s*$", "", text, flags=re.MULTILINE)
    return text.strip()


def render_sketch(headers: list[Path], sources: list[Path]) -> str:
    by_name = {path.name: path for path in headers + sources}
    missing = [name for name in HEADERS_IN_ORDER + SOURCES_IN_ORDER if name not in by_name]
    if missing:
        raise SystemExit(f"Missing source files needed for the standalone sketch: {', '.join(missing)}")

    sections = [
        "// Generated from ../include and ../src by tools/export_wokwi.py.\n"
        "// Edit the modular source files, then rerun the exporter to refresh this sketch.\n"
        "#include <Arduino.h>\n"
        "#include <DHT.h>\n"
        "#include <DallasTemperature.h>\n"
        "#include <OneWire.h>\n"
        "#include <Wire.h>\n"
        "#include <LiquidCrystal_I2C.h>\n"
        "#include <cstring>"
    ]
    for name in HEADERS_IN_ORDER:
        sections.append(f"// ---- {name} ----\n{flatten_source(by_name[name])}")
    for name in SOURCES_IN_ORDER:
        sections.append(f"// ---- {name} ----\n{flatten_source(by_name[name])}")
    return "\n\n".join(sections) + "\n"


def main() -> None:
    headers = sorted((ROOT / "include").glob("*.h"))
    sources = sorted((ROOT / "src").glob("*.cpp"))
    project_files = headers + sources
    if not headers or not sources:
        raise SystemExit("Expected at least one include/*.h and src/*.cpp file")

    flattened_names = [path.name.casefold() for path in project_files]
    if len(flattened_names) != len(set(flattened_names)):
        raise SystemExit("Two source files have the same name; flat export would overwrite one")

    available_local_files = {path.name.casefold() for path in project_files}
    for path in project_files:
        for include_name in LOCAL_INCLUDE.findall(path.read_text(encoding="utf-8")):
            if "/" in include_name or "\\" in include_name:
                raise SystemExit(f"Nested local include cannot be flattened: {path}: {include_name}")
            if include_name.casefold() not in available_local_files:
                raise SystemExit(f"Unresolved local include in flat export: {path}: {include_name}")

    diagram = ROOT / "diagram.json"
    json.loads(diagram.read_text(encoding="utf-8"))
    OUTPUT.mkdir(exist_ok=True)

    # Remove only managed export files so unrelated user files survive.
    managed_names = {"diagram.json", "sketch.ino", "libraries.txt"}
    managed_names.update(path.name for path in project_files)
    for old_file in OUTPUT.iterdir():
        if old_file.is_file() and (
            old_file.name in managed_names or old_file.suffix.casefold() in {".h", ".cpp"}
        ):
            old_file.unlink()

    shutil.copy2(diagram, OUTPUT / "diagram.json")
    (OUTPUT / "sketch.ino").write_text(
        render_sketch(headers, sources), encoding="utf-8"
    )
    (OUTPUT / "libraries.txt").write_text("\n".join(LIBRARIES) + "\n", encoding="utf-8")

    print(f"Exported one standalone sketch and diagram to {OUTPUT}")
    print("Validated diagram.json, required modules, and all quoted project-local includes.")


if __name__ == "__main__":
    main()
