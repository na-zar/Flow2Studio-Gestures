"""Inspect the actual generated ZIP, including malicious-extra regressions."""

import importlib.util
import shutil
import stat
import sys
import tempfile
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from distribution import collect_sources, verify_archive  # noqa: E402 - local script module

spec = importlib.util.spec_from_file_location(
    "source_snapshot", root / "scripts/source-manifest.py"
)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def rejected(action):
    try:
        action()
    except (ValueError, FileNotFoundError):
        return
    raise AssertionError("Unexpected distribution content accepted")


with tempfile.TemporaryDirectory(prefix="flow2 source ") as temp:
    directory = Path(temp)
    archive = directory / "source.zip"
    manifest = module.snapshot(root, directory / "manifest.json", archive)
    assert (
        manifest["sourceOnly"]
        and manifest["applicationIdentifier"] == "io.github.na-zar.Flow2StudioGestures"
    )
    assert verify_archive(root, archive) == manifest
    with zipfile.ZipFile(archive) as zipped:
        build = next(
            entry for entry in zipped.infolist() if entry.filename.endswith("/scripts/build-app.sh")
        )
        assert build.external_attr >> 16 & 0o111
    for extra in [
        "firmware-bundle/oem.bin",
        "firmware/patches-68.json",
        ".git/objects/upstream",
        "resources/assets/support.jpg",
        "resources/new.js",
    ]:
        corrupt = directory / "corrupt.zip"
        shutil.copyfile(archive, corrupt)
        with zipfile.ZipFile(corrupt, "a") as zipped:
            zipped.writestr(
                "Flow2-Studio-" + manifest["applicationVersion"] + "/" + extra, b"unreviewed"
            )
        rejected(lambda corrupt=corrupt: verify_archive(root, corrupt))
    corrupt = directory / "link.zip"
    with zipfile.ZipFile(archive) as source, zipfile.ZipFile(corrupt, "w") as target:
        for info in source.infolist():
            raw = source.read(info.filename)
            if info.filename.endswith("/mac/Studio.m"):
                info.external_attr = (stat.S_IFLNK | 0o777) << 16
            target.writestr(info, raw)
    rejected(lambda corrupt=corrupt: verify_archive(root, corrupt))
    # Rewrite every member, preserving identical payloads/hashes: a shared
    # malicious root must never make traversal paths pass inventory validation.
    prefix = "Flow2-Studio-" + manifest["applicationVersion"] + "/"
    for unsafe_root in ["../", "./", "/", "C:/", "unexpected/"]:
        corrupt = directory / "root.zip"
        with zipfile.ZipFile(archive) as source, zipfile.ZipFile(corrupt, "w") as target:
            for info in source.infolist():
                raw = source.read(info.filename)
                info.filename = unsafe_root + info.filename[len(prefix) :]
                target.writestr(info, raw)
        rejected(lambda corrupt=corrupt: verify_archive(root, corrupt))
    for unsafe_member in ["../LICENSE", "./LICENSE", "mac/../LICENSE", "mac\\Studio.m", "/LICENSE"]:
        corrupt = directory / "member.zip"
        shutil.copyfile(archive, corrupt)
        with zipfile.ZipFile(corrupt, "a") as target:
            target.writestr(prefix + unsafe_member, b"unreviewed")
        rejected(lambda corrupt=corrupt: verify_archive(root, corrupt))
    fixture = directory / "fixture"
    for name, path in collect_sources(root):
        target = fixture / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)
    for name in [
        "resources/secret.key",
        "resources/new.js",
        "firmware-bundle/oem.bin",
        "firmware/patches-68.json",
        "unreviewed.txt",
    ]:
        extra = fixture / name
        extra.write_bytes(b"unreviewed")
        rejected(lambda: collect_sources(fixture))
        extra.unlink()
    reviewed = fixture / "mac/Studio.m"
    reviewed.unlink()
    reviewed.symlink_to(root / "mac/Studio.m")
    rejected(lambda: collect_sources(fixture))
print(
    "Passed: final ZIP inventory/bytes/hashes/notices/modes; firmware, patch metadata, Git ancestry files, artwork, unexpected files and symlinks rejected."
)
