#!/usr/bin/env python3
"""Check that this machine has the toolchain pinned in deps/manifest.json.

The manifest is the single source of truth: this script only reads it, so a
pin and the check that enforces it cannot drift apart.

Exit status is 0 when every required tool is present and new enough, 1 when a
required tool is missing or too old, and 2 when the manifest itself cannot be
read. Optional tools that are missing are reported as warnings; they are only
needed for the layers that use them.
"""

from __future__ import annotations

import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

DEFAULT_VERSION_PATTERN = r"(\d+\.\d+(?:\.\d+)?)"
MANIFEST = Path(__file__).resolve().parent.parent / "deps" / "manifest.json"


def parse_version(text: str) -> tuple[int, ...]:
    """Turn '3.28.3' into (3, 28, 3); missing components become zero."""
    parts = [int(part) for part in text.split(".") if part.isdigit()]
    while len(parts) < 3:
        parts.append(0)
    return tuple(parts[:3])


def detect_version(tool: dict) -> tuple[str | None, str]:
    """Return (version string or None, raw output) for one manifest entry."""
    command = shutil.which(tool["command"])
    if command is None:
        return None, ""
    try:
        result = subprocess.run(
            [command, *tool.get("version_args", ["--version"])],
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
    except (OSError, subprocess.SubprocessError) as error:  # noqa: BLE001 - reported, not raised
        return None, str(error)
    output = (result.stdout or "") + (result.stderr or "")
    pattern = tool.get("version_pattern", DEFAULT_VERSION_PATTERN)
    match = re.search(pattern, output)
    return (match.group(1) if match else None), output.strip()


def main() -> int:
    try:
        manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        print(f"error: cannot read {MANIFEST}: {error}", file=sys.stderr)
        return 2

    failures: list[str] = []
    warnings: list[str] = []
    rows: list[tuple[str, str, str, str]] = []

    for tool in manifest.get("tools", []):
        status = tool.get("status", "required")
        version, _ = detect_version(tool)
        minimum = tool.get("minimum", "")
        if version is None:
            message = f"{tool['name']}: not found - {tool.get('install_hint', '')}"
            (failures if status == "required" else warnings).append(message)
            rows.append((tool["name"], "MISSING", f">= {minimum}", status))
            continue
        if minimum and parse_version(version) < parse_version(minimum):
            message = (
                f"{tool['name']}: {version} is older than {minimum} - "
                f"{tool.get('install_hint', '')}"
            )
            (failures if status == "required" else warnings).append(message)
            rows.append((tool["name"], f"OLD {version}", f">= {minimum}", status))
            continue
        rows.append((tool["name"], f"ok {version}", f">= {minimum}", status))

    print(f"toolchain check against {MANIFEST.relative_to(MANIFEST.parent.parent)}")
    width = max(len(row[0]) for row in rows) if rows else 0
    for name, state, minimum, status in rows:
        print(f"  {name.ljust(width)}  {state.ljust(16)}  {minimum.ljust(8)}  {status}")

    pinned = manifest.get("libraries", [])
    if pinned:
        print("pinned archives (fetched by CMake, hash-checked):")
        for library in pinned:
            print(
                f"  {library['name']} {library['version']}  "
                f"{library['license']}  sha256 {library['sha256'][:12]}..."
            )

    for warning in warnings:
        print(f"warning: {warning}", file=sys.stderr)
    for failure in failures:
        print(f"error: {failure}", file=sys.stderr)

    if failures:
        print(f"{len(failures)} required tool(s) missing or too old", file=sys.stderr)
        return 1
    print("all required tools present")
    return 0


if __name__ == "__main__":
    sys.exit(main())
