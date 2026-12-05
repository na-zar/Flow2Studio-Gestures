"""Applicable source-only checks; skipped upstream coverage is explicit."""

import argparse
import os
import platform
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument(
    "--portable",
    action="store_true",
    help="run C/Python only; explicitly skip macOS native/build gates",
)
args = parser.parse_args()
failed = []


def run(label, command, timeout=60):
    print("CHECK: " + label, flush=True)
    try:
        result = subprocess.run(command, cwd=root, timeout=timeout)
        if result.returncode:
            failed.append(label)
    except (subprocess.TimeoutExpired, OSError) as error:
        print("FAILED: " + str(error), flush=True)
        failed.append(label)


for name in [
    "package",
    "source-snapshot",
    "distribution",
    "dmg-layout",
    "gesture-storage-capacity",
    "independent-capacity",
]:
    run("Python " + name, [sys.executable, "tests/" + name + ".py"])
run("source-only firmware UI", ["node", "tests/firmware-policy.cjs"])
with tempfile.TemporaryDirectory(prefix="flow2 checks ") as temp:
    compiler = shutil.which(os.environ.get("CC", "cc"))
    if not compiler:
        failed.append("C compiler unavailable")
    else:
        for name in ["backup-file", "editing-policy", "keymap", "usb-battery"]:
            output = str(Path(temp) / name)
            before = len(failed)
            run(
                "C compile " + name,
                [
                    compiler,
                    "-std=c11",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    "tests/" + name + ".c",
                    "-o",
                    output,
                ],
            )
            if before == len(failed):
                run("C run " + name, [output])
        for optimization in ["-O0", "-O2"]:
            output = str(Path(temp) / ("gesture-" + optimization[1:]))
            before = len(failed)
            run(
                "gesture compile " + optimization,
                [
                    compiler,
                    "-std=c11",
                    optimization,
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    "tests/gesture-engine.c",
                    "firmware/gesture-engine.c",
                    "-o",
                    output,
                ],
            )
            if before == len(failed):
                run("gesture trace " + optimization, [output])
            output = str(Path(temp) / ("gesture-config-" + optimization[1:]))
            before = len(failed)
            run(
                "independent config compile " + optimization,
                [
                    compiler,
                    "-std=c11",
                    optimization,
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    "tests/gesture-config.c",
                    "firmware/gesture-config.c",
                    "-o",
                    output,
                ],
            )
            if before == len(failed):
                run("independent config trace " + optimization, [output])
        output = str(Path(temp) / "gesture-sanitize")
        before = len(failed)
        run(
            "gesture sanitizer compile",
            [
                compiler,
                "-std=c11",
                "-O1",
                "-g",
                "-fsanitize=address,undefined",
                "-fno-omit-frame-pointer",
                "tests/gesture-engine.c",
                "firmware/gesture-engine.c",
                "-o",
                output,
            ],
        )
        if before == len(failed):
            run("gesture sanitizer trace", [output])
        output = str(Path(temp) / "gesture-config-sanitize")
        before = len(failed)
        run(
            "independent config sanitizer compile",
            [
                compiler,
                "-std=c11",
                "-O1",
                "-g",
                "-fsanitize=address,undefined",
                "-fno-omit-frame-pointer",
                "tests/gesture-config.c",
                "firmware/gesture-config.c",
                "-o",
                output,
            ],
        )
        if before == len(failed):
            run("independent config sanitizer trace", [output])
        for variant, flags in [
            ("O0", ["-O0"]),
            ("O2", ["-O2"]),
            ("sanitize", ["-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]),
        ]:
            output = str(Path(temp) / ("gesture-session-" + variant))
            before = len(failed)
            run(
                "gesture transaction compile " + variant,
                [
                    compiler,
                    "-std=c11",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    *flags,
                    "tests/gesture-session.c",
                    "firmware/gesture-session.c",
                    "firmware/gesture-config.c",
                    "-o",
                    output,
                ],
            )
            if before == len(failed):
                run("gesture transaction trace " + variant, [output])
        output = str(Path(temp) / "gesture-storage-model")
        before = len(failed)
        run(
            "storage atomic-word model compile",
            [
                compiler,
                "-std=c11",
                "-O1",
                "-g",
                "-fsanitize=address,undefined",
                "tests/gesture-storage-model.c",
                "-o",
                output,
            ],
        )
        if before == len(failed):
            run("storage model (atomic-word assumptions; no hardware durability claim)", [output])
        output = str(Path(temp) / "gesture-storage-mirror")
        before = len(failed)
        run(
            "legacy RAM-mirror counterexample compile",
            [
                compiler,
                "-std=c11",
                "-O1",
                "-g",
                "-Wno-unused-function",
                "-fsanitize=address,undefined",
                "tests/gesture-storage-mirror.c",
                "-o",
                output,
            ],
        )
        if before == len(failed):
            run("demonstrate legacy retry can report unpersisted data", [output])
    if not args.portable and platform.system() == "Darwin":
        for name, sources, frameworks in [
            ("source-only", ["mac/FlowFirmware.m"], ["Foundation"]),
            ("preferences", [], ["Foundation"]),
            ("deferred", ["mac/FlowDeferredStore.m"], ["Foundation"]),
            ("updates", ["mac/FlowUpdates.m"], ["AppKit"]),
        ]:
            output = str(Path(temp) / ("native-" + name))
            command = [
                "xcrun",
                "clang",
                "-fobjc-arc",
                "-fblocks",
                "-Wall",
                "-Wextra",
                "tests/native-" + name + ".m",
            ] + sources
            for framework in frameworks:
                command += ["-framework", framework]
            before = len(failed)
            run("native compile " + name, command + ["-o", output])
            if before == len(failed):
                run("native run " + name, [output])
        # Compile every retained native suite. GUI/resource-fixture runtime
        # coverage stays separate from this hardware-free build gate.
        for name, sources, framework in [
            ("events", [], "AppKit"),
            ("window", [], "AppKit"),
            ("localization", ["mac/FlowLocalization.m"], "Foundation"),
        ]:
            output = str(Path(temp) / ("native-" + name))
            run(
                "native compile " + name + " (runtime excluded)",
                [
                    "xcrun",
                    "clang",
                    "-fobjc-arc",
                    "-fblocks",
                    "-Wall",
                    "-Wextra",
                    "tests/native-" + name + ".m",
                ]
                + sources
                + ["-framework", framework, "-o", output],
            )
        run(
            "universal macOS app build + final ZIP/app inspection",
            ["bash", "scripts/build-app.sh"],
            timeout=300,
        )
    else:
        print(
            "SKIP: macOS native and universal app build gates ("
            + ("--portable requested" if args.portable else "requires macOS")
            + ")",
            flush=True,
        )
print(
    "STALE UPSTREAM: localization-catalog.py fails on baseline HTML text 'Зона 1' absent from locales.json; unchanged test excluded, localization completeness unverified."
)
print(
    "STALE UPSTREAM: control-release.c line 15 rejects release 0.10 accepted by current FlowControl.h; unchanged test excluded, no release compatibility claim."
)
print(
    "LIMIT: legacy atomic-word storage model does not match the RAM-mirror/64KiB-erase backend; mirror counterexample demonstrates a false-success retry. No power-loss safety established."
)
print(
    "SKIP: upstream models-v14.c and firmware-migration.c require excluded OEM/Studio .bin fixtures; no firmware-image tests claimed."
)
print(
    "SKIP: upstream browser/UI suites have no installed test harness and retain release/firmware-era assertions; no UI acceptance claimed."
)
print(
    "SKIP: native-window/events/localization runtime requires separate GUI/bundle fixtures; their compilation is mandatory on macOS; no application launch, DMG mounting, notarization, or hardware validation performed."
)
if failed:
    print("FAILED checks: " + ", ".join(failed))
    sys.exit(1)
print("Passed applicable source-only checks; skipped coverage above remains unverified.")
