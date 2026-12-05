#!/usr/bin/env python3
"""Inspect pinned local MODEL84 inputs, emitting only hashes/offsets/facts.

No hardware, network, upstream imports, patch application, or firmware output.
LLVM decodes a temporary private ELF container; neither OEM bytes nor decoded
instruction listings are printed. Direct-branch hits are a search inventory,
not a complete control-flow proof: literal pools can decode as instructions,
and indirect branches require human analysis. See the dated research report.
"""

import argparse
import hashlib
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

PIN = "ee11eeb92d925462991270da06c0dc09e1cbf0d9"
BASE = 0x08000000
ENTRIES = {
    "ee_invalidate": 0x67E8,
    "ee_defaults": 0x6868,
    "ee_defaults_alias": 0x68F8,
    "startup_storage": 0x699C,
    "ee_read_byte": 0x71B8,
    "ee_read_word": 0x71D6,
    "ee_read_dword": 0x71F4,
    "ee_write_byte": 0x720E,
    "ee_write_word": 0x7226,
    "ee_write_dword": 0x723E,
    "ee_update_block": 0x7254,
    "ee_update_byte": 0x7288,
    "ee_update_word": 0x72A4,
    "ee_update_dword": 0x72C0,
    "ee_init_alias": 0x72DC,
    "ee_erase_alias": 0x72E0,
    "ee_read_block": 0x72E4,
    "ee_write_block": 0x72EE,
    "mirror_clear": 0x72F8,
    "session_open": 0x7318,
    "session_close": 0x7334,
    "erase_logical_store": 0x7354,
    "raw_read": 0x7388,
    "compact": 0x73B0,
    "compact_if_full": 0x7418,
    "raw_write": 0x7430,
    "recover": 0x7508,
    "backing_init": 0x75F0,
    "backing_erase": 0x75FE,
    "backing_read_units": 0x7612,
    "backing_read_unit": 0x7642,
    "backing_write_units": 0x7648,
    "backing_write_unit": 0x76AC,
    "spi_select": 0x76C0,
    "spi_write_enable": 0x76D0,
    "spi_addressed_command": 0x76EC,
    "spi_status": 0x7750,
    "spi_wait": 0x7782,
    "spi_wait_default": 0x77AA,
    "spi_init_alias": 0x77B0,
    "spi_block_erase": 0x77B4,
    "spi_read": 0x77EE,
    "spi_program": 0x782A,
    "macro_stream_byte": 0x7CE8,
    "key_address": 0x7CFE,
    "key_read": 0x7D10,
    "key_write": 0x7D3C,
    "keys_reset": 0x7D66,
    "keys_read_buffer": 0x7DAA,
    "keys_write_buffer": 0x7DD8,
    "macros_read_buffer": 0x7E24,
    "macros_write_buffer": 0x7E52,
    "macros_clear": 0x7E7A,
    "macro_invoke": 0x7E94,
    "via_valid": 0x89A8,
    "via_valid_set": 0x89D0,
    "via_state_read": 0x8A04,
    "via_state_write": 0x8A10,
    "via_reset": 0x8A24,
    "via_init": 0x8A44,
    "spi_init": 0x9270,
    "spi_begin": 0x9368,
    "spi_command_byte": 0x9388,
    "spi_transmit": 0x93D0,
    "spi_receive": 0x93E4,
    "spi_end": 0x93F8,
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def elf_container(data):
    names = b"\0.text\0.shstrtab\0"
    data_at = 52
    names_at = data_at + len(data)
    sections_at = (names_at + len(names) + 3) & ~3
    header = struct.pack(
        "<16sHHIIIIIHHHHHH",
        b"\x7fELF\x01\x01\x01" + bytes(9),
        2,
        40,
        1,
        BASE,
        0,
        sections_at,
        0x05000000,
        52,
        0,
        0,
        40,
        3,
        2,
    )
    sections = bytes(40)
    sections += struct.pack("<10I", 1, 1, 6, BASE, data_at, len(data), 0, 0, 2, 0)
    sections += struct.pack("<10I", 7, 3, 0, 0, names_at, len(names), 0, 0, 1, 0)
    return header + data + names + bytes(sections_at - names_at - len(names)) + sections


def inspect(root, objdump):
    head = subprocess.check_output(
        ["git", "rev-parse", "HEAD"],
        cwd=root,
        text=True,
        stderr=subprocess.PIPE,
    ).strip()
    if head != PIN:
        raise ValueError("upstream HEAD does not match the authorized source pin")
    paths = [
        "firmware/source-pins.json",
        "firmware/touch-models.json",
        "firmware/touch-model-84.h",
        "firmware/touch-overlay-84.json",
        "firmware/patches-84.json",
        "firmware/prepare-touch-models.py",
        "firmware/build.py",
        "firmware/build-touch.py",
        "firmware/touch-storage.inc",
        "firmware-bundle/OEM14-SOURCE.md",
        "firmware-bundle/model-84-v14.json",
        "firmware-bundle/factory-84-usb14.bin",
        "firmware-bundle/studio-v14-84.bin",
        "mac/FlowFlashCore.h",
        "mac/FlowDFUWire.h",
        "mac/FlowFirmware.m",
        "mac/FlowModels.h",
        "mac/FlowTransport.m",
    ]
    files = {name: (root / name).read_bytes() for name in paths}
    pins = json.loads(files["firmware/source-pins.json"])["84"]
    model = json.loads(files["firmware/touch-models.json"])["84"]
    overlay = json.loads(files["firmware/touch-overlay-84.json"])
    catalog = json.loads(files["firmware-bundle/model-84-v14.json"])
    factory = files["firmware-bundle/factory-84-usb14.bin"]
    studio = files["firmware-bundle/studio-v14-84.bin"]
    if len(factory) != 262144 or digest(factory) != pins["factory"]:
        raise ValueError("factory image mismatch")
    if digest(files["firmware/patches-84.json"]) != pins["sources"]:
        raise ValueError("pinned patch-source digest mismatch")
    if digest(studio) != overlay["target"] or digest(studio) != catalog["images"][1]["sha256"]:
        raise ValueError("studio overlay/catalog mismatch")
    if model["raw_read"] != 0x7388 or model["raw_write"] != 0x7430:
        raise ValueError("raw entry metadata mismatch")
    # Compare unchanged backend sections directly, without reconstructing images.
    ranges = [
        ("reset_and_defaults", 0x67E8, 0x6910),
        ("raw_and_physical_backend", 0x72F8, 0x7898),
        ("keys_and_macros", 0x7CE8, 0x7ED8),
        ("via_reset_and_init", 0x89A8, 0x8A62),
        ("spi_transport", 0x9270, 0x9424),
    ]
    comparisons = [
        {
            "name": name,
            "start_offset": hex(start),
            "end_exclusive_offset": hex(end),
            "factory_sha256": digest(factory[start:end]),
            "studio_identical": factory[start:end] == studio[start:end],
        }
        for name, start, end in ranges
    ]
    # A private temporary ELF is removed on exit; no firmware artifact is emitted.
    with tempfile.TemporaryDirectory(prefix="flow-storage-inspection-") as temp:
        path = Path(temp) / "private.elf"
        path.write_bytes(elf_container(factory))
        decoded = subprocess.check_output(
            [
                objdump,
                "-d",
                "--triple=thumbv7m-none-eabi",
                "--no-show-raw-insn",
                str(path),
            ],
            text=True,
            stderr=subprocess.PIPE,
        )
    incoming = {name: [] for name in ENTRIES}
    by_address = {BASE + offset: name for name, offset in ENTRIES.items()}
    for line in decoded.splitlines():
        match = re.match(r"\s*([0-9a-f]+):\s+(bl|b\.w)\s+0x([0-9a-f]+)", line)
        if match:
            source, target = int(match[1], 16), int(match[3], 16)
            if target in by_address:
                incoming[by_address[target]].append(hex(source))
    holes = model["holes"]
    protected = [
        40 + (i // 2 // len(holes)) * 180 + holes[i // 2 % len(holes)] * 2 + i % 2
        for i in range(model["protected"])
    ]
    if len(set(protected)) != 72 or len(holes) != 6 or model["positions"] != 90:
        raise ValueError("MODEL84 protected geometry mismatch")
    tail = max(i for i, value in enumerate(factory) if value) + 1
    return {
        "inspection_version": 1,
        "source_commit": head,
        "model": 84,
        "read_only": True,
        "physical_access": False,
        "source_sha256": {name: digest(data) for name, data in files.items()},
        "image_length": len(factory),
        "normalized_factory_zero_suffix_start": hex(tail),
        "zero_suffix_is_not_an_allocation": True,
        "metadata_base_sha256": model["base_sha256"],
        "backend_comparisons": comparisons,
        "protected_logical_byte_offsets": [hex(i) for i in protected],
        "direct_branch_inventory": {
            name: {"entry": hex(BASE + offset), "incoming_sites": incoming[name]}
            for name, offset in ENTRIES.items()
        },
        "limits": [
            "Direct BL/B.W search is not exhaustive reachability or hardware identification.",
            "No physical contents, JEDEC ID, electrical durability, or bootloader inspected.",
            "Byte equality proves these image slices are unchanged, not power-loss safety.",
            "Semantic interpretation, erase footprint, ownership and gates are in the report.",
        ],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path, help="read-only pinned local upstream checkout")
    parser.add_argument(
        "--objdump",
        default=shutil.which("llvm-objdump")
        or "/Library/Developer/CommandLineTools/usr/bin/llvm-objdump",
    )
    args = parser.parse_args()
    try:
        result = inspect(args.upstream.resolve(), args.objdump)
    except (OSError, ValueError, KeyError, subprocess.SubprocessError):
        parser.exit(
            1,
            "Inspection failed: check pins, input files and LLVM availability; no listing emitted.\n",
        )
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
