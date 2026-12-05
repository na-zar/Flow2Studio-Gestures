"""Reviewed source-only distribution policy. No recursive packaging."""

import hashlib
import json
import os
import plistlib
import re
import shutil
import stat
import zipfile
from pathlib import Path, PurePosixPath

IDENTITY = "io.github.na-zar.Flow2StudioGestures"
# These are local development state, never archive inputs. Do not inspect Beads.
IGNORED_ROOTS = {
    ".git",
    ".beads",
    ".beads.gate.lock",
    ".dolt",
    ".coordination",
    ".codegraph",
    ".agents",
    ".venv",
    ".ruff_cache",
    "dist",
    "node_modules",
    "research-cache",
}
IGNORED_CACHE = {"__pycache__", ".DS_Store"}
LOCAL_BUILD_PATHS = {"frontend/node_modules", "frontend/.test-output"}
FORBIDDEN_SUFFIXES = {
    ".bin",
    ".hex",
    ".uf2",
    ".dfu",
    ".icns",
    ".png",
    ".jpg",
    ".jpeg",
    ".gif",
    ".zip",
    ".dmg",
    ".p12",
    ".pfx",
    ".key",
}


def application_version(root):
    script = (Path(root) / "scripts/build-app.sh").read_text()
    match = re.search(r"<key>CFBundleShortVersionString</key><string>([^<]+)</string>", script)
    if not match or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?", match[1]):
        raise ValueError("Invalid source application version")
    return match[1]


def safe_name(name):
    path = PurePosixPath(name)
    if (
        not isinstance(name, str)
        or not name
        or path.is_absolute()
        or any(p in (".", "..") for p in name.split("/"))
        or "\\" in name
    ):
        raise ValueError("Unsafe distribution path: " + str(name))
    if path.suffix.lower() in FORBIDDEN_SUFFIXES or any(
        p in (".git", ".beads", "assets", "images") for p in path.parts
    ):
        raise ValueError("Excluded distribution input: " + name)
    if path.name.startswith(("patches-", "overlay-", "source-pins")) or (
        path.name.startswith("model-") and path.name.endswith("-v14.json")
    ):
        raise ValueError("Excluded firmware metadata: " + name)
    return name


def policy(root):
    data = json.loads((Path(root) / "scripts/distribution-files.json").read_text())
    sources = data["source"]
    if sources != sorted(set(sources)):
        raise ValueError("Source allowlist must be sorted and unique")
    for name in sources:
        safe_name(name)
    if not set(data["ui"]) <= set(sources) or not set(data["legal"].values()) <= set(sources):
        raise ValueError("App inputs must be reviewed source files")
    for name in data["ui"]:
        if not name.startswith("resources/") or "/" in name[len("resources/") :]:
            raise ValueError("Invalid UI allowlist path: " + name)
    for name in data["legal"]:
        safe_name(name)
    return data


def collect_sources(root):
    root = Path(root).resolve()
    expected = set(policy(root)["source"])
    actual = set()

    def inspect(folder):
        for entry in os.scandir(folder):
            path = Path(entry.path)
            relative = path.relative_to(root)
            name = relative.as_posix()
            if len(relative.parts) == 1 and entry.name in IGNORED_ROOTS:
                continue
            if name in LOCAL_BUILD_PATHS:
                continue
            if entry.is_symlink():
                raise ValueError("Distribution must not follow symlinks: " + name)
            if entry.name in IGNORED_CACHE or entry.name.endswith(".pyc"):
                continue
            if entry.is_dir(follow_symlinks=False):
                if not any(p.startswith(name + "/") for p in expected):
                    raise ValueError("Unreviewed source directory: " + name)
                inspect(path)
            elif entry.is_file(follow_symlinks=False):
                if name not in expected:
                    raise ValueError("Unreviewed source file: " + name)
                actual.add(name)
            else:
                raise ValueError("Non-regular distribution input: " + name)

    inspect(root)
    if expected != actual:
        raise ValueError("Missing reviewed source files: " + ", ".join(sorted(expected - actual)))
    return [(name, root / name) for name in sorted(expected)]


def stage_resources(root, app):
    root, app = Path(root), Path(app)
    collect_sources(root)
    data = policy(root)
    for source in data["ui"]:
        target = app / "Contents/Resources/ui" / Path(source).name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / source, target)
    for destination, source in data["legal"].items():
        target = app / "Contents/Resources/Legal" / destination
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / source, target)


def verify_archive(root, archive):
    expected = {name: file.read_bytes() for name, file in collect_sources(root)}
    with zipfile.ZipFile(archive) as zipped:
        entries = zipped.infolist()
        names = [entry.filename for entry in entries]
        if len(names) != len(set(names)):
            raise ValueError("Duplicate source ZIP members")
        prefix = "Flow2-Studio-" + application_version(root) + "/"
        for name in names:
            if not name.startswith(prefix):
                raise ValueError("Unexpected source ZIP root")
            safe_name(name[len(prefix) :])
        manifest_name = prefix + "source-manifest.json"
        if set(names) != {prefix + name for name in expected} | {manifest_name}:
            raise ValueError("Source ZIP does not match the reviewed file allowlist")
        for entry in entries:
            if stat.S_ISLNK(entry.external_attr >> 16) or entry.is_dir():
                raise ValueError("Source ZIP contains link/directory: " + entry.filename)
        manifest = json.loads(zipped.read(manifest_name))
        records = manifest["files"]
        if len(records) != len(expected) or {item["path"] for item in records} != set(expected):
            raise ValueError("Source manifest does not match allowlist")
        for record in records:
            name = record["path"]
            data = zipped.read(prefix + name)
            if (
                data != expected[name]
                or len(data) != record["bytes"]
                or hashlib.sha256(data).hexdigest() != record["sha256"]
            ):
                raise ValueError("Source ZIP bytes/hash mismatch: " + name)
        if zipped.testzip() is not None:
            raise ValueError("Source ZIP CRC failure")
    return manifest


def verify_app(root, app):
    root, app = Path(root), Path(app)
    if app.is_symlink():
        raise ValueError("App root must not be a symlink")
    data = policy(root)
    expected = {
        "Contents/Info.plist",
        "Contents/MacOS/Flow2Studio",
        "Contents/Resources/Legal/source-manifest.json",
        "Contents/_CodeSignature/CodeResources",
    }
    mapped = {"Contents/Resources/ui/" + Path(name).name: name for name in data["ui"]}
    mapped.update(
        {"Contents/Resources/Legal/" + name: source for name, source in data["legal"].items()}
    )
    expected.update(mapped)
    actual = set()
    for folder, directories, files in os.walk(app, followlinks=False):
        for name in directories + files:
            path = Path(folder) / name
            relative = path.relative_to(app).as_posix()
            if path.is_symlink():
                raise ValueError("App contains a symlink: " + relative)
            if path.is_dir():
                if not any(p.startswith(relative + "/") for p in expected):
                    raise ValueError("Unexpected app directory: " + relative)
            elif path.is_file():
                actual.add(relative)
            else:
                raise ValueError("Non-regular app input: " + relative)
    if actual != expected:
        raise ValueError("Unexpected/missing app files: " + str(sorted(actual ^ expected)))
    for destination, source in mapped.items():
        if (app / destination).read_bytes() != (root / source).read_bytes():
            raise ValueError("App resource bytes changed: " + destination)
    info = plistlib.loads((app / "Contents/Info.plist").read_bytes())
    if info["CFBundleIdentifier"] != IDENTITY or "CFBundleIconFile" in info:
        raise ValueError("App identity/icon policy mismatch")
    config = json.loads((app / "Contents/Resources/ui/update-config.json").read_text())
    if config["repository"] != "":
        raise ValueError("Automatic repository updates must be disabled")
    executable = app / "Contents/MacOS/Flow2Studio"
    if not executable.stat().st_mode & 0o111 or executable.read_bytes()[:4] not in (
        b"\xca\xfe\xba\xbe",
        b"\xbe\xba\xfe\xca",
        b"\xcf\xfa\xed\xfe",
        b"\xfe\xed\xfa\xcf",
    ):
        raise ValueError("App executable is not executable Mach-O")
    manifest = json.loads((app / "Contents/Resources/Legal/source-manifest.json").read_text())
    records = {name: file.read_bytes() for name, file in collect_sources(root)}
    if len(manifest["files"]) != len(records) or {
        item["path"] for item in manifest["files"]
    } != set(records):
        raise ValueError("App source inventory does not match allowlist")
    for item in manifest["files"]:
        raw = records[item["path"]]
        if item["bytes"] != len(raw) or item["sha256"] != hashlib.sha256(raw).hexdigest():
            raise ValueError("App source inventory hash mismatch: " + item["path"])
