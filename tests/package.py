"""Source-only policy and bridge guard; never accesses hardware."""

import json
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from distribution import collect_sources, policy  # noqa: E402 - local script module

files = {name for name, _ in collect_sources(root)}
assert (root / "LICENSE").read_text().startswith("MIT License\n")
assert "Copyright (c) 2026 BagaT2K" in (root / "LICENSE").read_text()
for name in ["scripts/vendor/ds_store-1.3.1.dist-info/LICENSE", "scripts/vendor/mac_alias-LICENSE"]:
    assert "Permission is hereby granted" in (root / name).read_text()
    assert name in files
assert "THIRD-PARTY-NOTICES.txt" in files and "docs/distribution.md" in files
assert json.loads((root / "resources/update-config.json").read_text())["repository"] == ""
assert not re.search(
    r"assets/|support-banner|kofi-button|support-qr", (root / "resources/index.html").read_text()
)
firmware = (root / "mac/FlowFirmware.m").read_text()
assert "FlowTransport" not in firmware and "#include" not in firmware
assert "IOKit" not in firmware and "@interface FlowDFU" not in firmware
studio = (root / "mac/Studio.m").read_text().split("didReceiveScriptMessage:", 1)[1]
guard = studio.index("if(FlowFirmwareActionIsMutation(action))")
status = studio.index('if([action isEqual:@"preparationStatus"])')
enumeration = studio.index("FlowDevices()")
assert guard < enumeration and status < enumeration
assert "FlowFirmwarePrepare(" not in studio and "FlowFirmwareReadBackup(" not in studio
# No removed local source include may be needed to build the export.
for name in files:
    path = root / name
    if path.suffix not in {".h", ".m", ".c", ".inc"}:
        continue
    for include in re.findall(r'^\s*#(?:include|import)\s+"([^"]+)"', path.read_text(), re.M):
        assert (path.parent / include).is_file(), (path, include)
assert set(policy(root)["ui"]) == {name for name in files if name.startswith("resources/")}
print(
    "Passed: source-only policy, MIT/component notices, update isolation, firmware bridge denial before enumeration, local includes; no hardware tested."
)
