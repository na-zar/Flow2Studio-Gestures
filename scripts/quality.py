"""Fast, locked quality checks for explicitly maintained first-party source.

Setup: uv sync --frozen --only-dev; npm ci --prefix frontend --ignore-scripts.
This runner never installs tools, touches hardware, or formats vendor/legacy code.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run(command: list[str]) -> int:
    print("QUALITY: " + " ".join(command), flush=True)
    try:
        return subprocess.run(command, cwd=ROOT, timeout=120, check=False).returncode
    except (OSError, subprocess.TimeoutExpired) as error:
        print(f"Quality tool failed: {error}", file=sys.stderr)
        return 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["check", "fix"], nargs="?", default="check")
    parser.add_argument("--only", default="frontend,python,c", help="comma-separated scopes")
    args = parser.parse_args()
    scopes = set(args.only.split(","))
    if not scopes or not scopes <= {"frontend", "python", "c"}:
        parser.error("--only must select frontend, python and/or c")
    paths = json.loads((ROOT / "scripts/quality-files.json").read_text())
    for kind in ("python", "c"):
        if paths[kind] != sorted(set(paths[kind])):
            raise ValueError(f"{kind} quality inventory must be sorted and unique")
        for name in paths[kind]:
            file = ROOT / name
            if Path(name).is_absolute() or ".." in Path(name).parts or file.is_symlink():
                raise ValueError(f"Unsafe quality path: {name}")
            if not file.is_file() or name.startswith(("scripts/vendor/", ".beads/", ".agents/")):
                raise ValueError(f"Quality input unavailable or outside maintained scope: {name}")
    binary_dir = ROOT / ".venv" / ("Scripts" if os.name == "nt" else "bin")
    suffix = ".exe" if os.name == "nt" else ""
    requirements = tomllib.loads((ROOT / "pyproject.toml").read_text())["dependency-groups"]["dev"]
    versions = dict(requirement.split("==", 1) for requirement in requirements)
    failed = False
    for name, kind in [("ruff", "python"), ("clang-format", "c")]:
        if kind not in scopes:
            continue
        executable = binary_dir / (name + suffix)
        if not executable.is_file():
            print(f"Missing {name}. Run: uv sync --frozen --only-dev", file=sys.stderr)
            return 1
        version = subprocess.check_output([str(executable), "--version"], text=True)
        if versions[name] not in version.split():
            print(f"Expected {name} {versions[name]}, got {version.strip()}", file=sys.stderr)
            return 1
        if kind == "python":
            format_flags = ["--check"] if args.mode == "check" else []
            lint_flags = [] if args.mode == "check" else ["--fix"]
            failed |= run([str(executable), "format", *format_flags, *paths[kind]]) != 0
            failed |= run([str(executable), "check", *lint_flags, *paths[kind]]) != 0
        else:
            flags = ["--dry-run", "--Werror"] if args.mode == "check" else ["-i"]
            failed |= run([str(executable), *flags, *paths[kind]]) != 0
    if "frontend" in scopes:
        if not (ROOT / "frontend/node_modules/@biomejs/biome/bin/biome").is_file():
            print("Missing Biome. Run: npm ci --prefix frontend --ignore-scripts", file=sys.stderr)
            return 1
        script = "quality" if args.mode == "check" else "quality:fix"
        failed |= run(["npm", "--prefix", "frontend", "run", script]) != 0
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
