"""Inspect a staged signed-app shape and a supplied real final app."""

import importlib.util
import json
import plistlib
import shutil
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from distribution import IDENTITY, stage_resources, verify_app  # noqa: E402 - local script module

spec = importlib.util.spec_from_file_location("snapshot", root / "scripts/source-manifest.py")
snapshot = importlib.util.module_from_spec(spec)
spec.loader.exec_module(snapshot)


def rejected(action):
    try:
        action()
    except ValueError:
        return
    raise AssertionError("Unexpected app content accepted")


with tempfile.TemporaryDirectory(prefix="flow2 app ") as temp:
    app = Path(temp) / "Flow2Studio.app"
    stage_resources(root, app)
    executable = app / "Contents/MacOS/Flow2Studio"
    executable.parent.mkdir(parents=True)
    executable.write_bytes(b"\xca\xfe\xba\xbe" + b"test fixture only")
    executable.chmod(0o755)
    (app / "Contents/Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": IDENTITY}))
    signature = app / "Contents/_CodeSignature/CodeResources"
    signature.parent.mkdir(parents=True)
    signature.write_text("fixture; not a valid signature")
    snapshot.snapshot(root, app / "Contents/Resources/Legal/source-manifest.json")
    verify_app(root, app)
    for name in [
        "Contents/Resources/oem.bin",
        "Contents/Resources/ui/extra.js",
        "Contents/Resources/Flow2Studio.icns",
        "Contents/Resources/firmware/patches-68.json",
    ]:
        extra = app / name
        extra.parent.mkdir(parents=True, exist_ok=True)
        extra.write_bytes(b"unreviewed")
        rejected(lambda: verify_app(root, app))
        extra.unlink()
        if extra.parent.name == "firmware":
            extra.parent.rmdir()
    extra = app / "Contents/Resources/outside"
    extra.symlink_to(root / "LICENSE")
    rejected(lambda: verify_app(root, app))
    extra.unlink()
    resource = app / "Contents/Resources/ui/update-config.json"
    resource.write_text(json.dumps({"repository": "BagaT2K/Flow2Studio"}))
    rejected(lambda: verify_app(root, app))
    shutil.copyfile(root / "resources/update-config.json", resource)
    info = app / "Contents/Info.plist"
    info.write_bytes(plistlib.dumps({"CFBundleIdentifier": "app.flow2studio"}))
    rejected(lambda: verify_app(root, app))
if len(sys.argv) > 1:
    verify_app(root, Path(sys.argv[1]))
    print(
        "Passed: supplied final app inventory, identity, source manifest and resource bytes (signature verified separately by build script)."
    )
print(
    "Passed: app-content fixtures reject firmware, artwork, additions, symlinks, upstream update config and old identity; fixture is not runtime/hardware validation."
)
