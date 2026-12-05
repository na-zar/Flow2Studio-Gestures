"""Capacity bounds and an experimental radix codec; no device/image access.

The radix encoding is an evaluated historical alternative, not the selected product format.
This proves its logical payload bound and round trips, not in-place migration.
"""

import random
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def aligned(n):
    return (n + 1) & ~1


def with_crc(payload):
    return aligned(payload + 2)


actions = tuple(
    i
    for i in range(340)
    if ((i <= 10 and i != 8) or 68 <= i <= 179 or 288 <= i <= 295 or 320 <= i <= 339)
)
assert len(actions) == 150
boundaries = tuple((a, b) for a in range(15, 86) for b in range(30, 86) if b >= a + 15)
assert len(boundaries) == 1596
existing = tuple(with_crc(n * 6 + n - 1) for n in (1, 2, 3))
full = tuple(with_crc(n * 12 + n - 1) for n in (1, 2, 3))
assert existing == (8, 16, 22) and full == (14, 28, 40)
assert 2 + sum(existing) + max(existing) + 2 == 72
assert 2 + sum(full) + max(full) + 2 == 126
for k in range(1, 11):
    sparse_record = 2 * k + 2  # selector/action pairs, fixed K, CRC16
    assert 2 + sum(existing) + sparse_record + max(22, sparse_record) + 2 == 74 + 2 * k
for count, expected in ((3, 78), (6, 80), (18, 92)):
    shared_record = with_crc(count)
    assert 2 + sum(existing) + shared_record + max(22, shared_record) + 2 == expected

header = (ROOT / "firmware/touch-model-84.h").read_text()
holes = tuple(map(int, re.search(r"#define HOLES_VALUES ([\d,]+)", header)[1].split(",")))
positions = int(re.search(r"#define POSITIONS (\d+)", header)[1])
protected = int(re.search(r"#define NV_PROTECTED (\d+)", header)[1])
assert protected == 72 and positions == 90 and len(holes) == 6
offsets = tuple(
    40 + ((i // 2) // len(holes)) * positions * 2 + holes[(i // 2) % len(holes)] * 2 + i % 2
    for i in range(protected)
)
assert len(set(offsets)) == 72
assert all(40 <= o < 40 + positions * 12 for o in offsets)
assert tuple((o - 40) // (positions * 2) for o in offsets[::12]) == tuple(range(6))

# Dense action ordinals 0..149, and one rank for the legal boundary choice.
# Counts are implied by the fixed profile slot and are not stored.
boundary_counts = {1: 1, 2: 71, 3: 1596}
payload_bytes = {
    n: ((150 ** (6 * n) * boundary_counts[n] - 1).bit_length() + 7) // 8 for n in (1, 2, 3)
}
radix_records = tuple(with_crc(payload_bytes[n]) for n in (1, 2, 3))
assert payload_bytes == {1: 6, 2: 12, 3: 18}
assert radix_records == (8, 14, 20)
assert 2 + sum(radix_records) + with_crc(3) + 20 + 2 == 72


def encode(ordinals, boundary_rank, count):
    assert len(ordinals) == 6 * count
    assert 0 <= boundary_rank < boundary_counts[count]
    value = boundary_rank
    for ordinal in ordinals:
        assert 0 <= ordinal < 150
        value = value * 150 + ordinal
    return value.to_bytes(payload_bytes[count], "little")


def decode(payload, count):
    value = int.from_bytes(payload, "little")
    assert len(payload) == payload_bytes[count]
    assert value < boundary_counts[count] * 150 ** (6 * count)
    reversed_ordinals = []
    for _ in range(6 * count):
        value, ordinal = divmod(value, 150)
        reversed_ordinals.append(ordinal)
    return tuple(reversed(reversed_ordinals)), value


rng = random.Random(18072)
round_trips = 0
for count in (1, 2, 3):
    for rank in range(boundary_counts[count]):
        for ordinals in (
            (0,) * (6 * count),
            (149,) * (6 * count),
            tuple(rng.randrange(150) for _ in range(6 * count)),
        ):
            assert decode(encode(ordinals, rank, count), count) == (ordinals, rank)
            round_trips += 1
    try:
        decode(
            (boundary_counts[count] * 150 ** (6 * count)).to_bytes(payload_bytes[count], "little"),
            count,
        )
    except AssertionError:
        pass
    else:
        raise AssertionError("out-of-range packed value accepted")

print(
    f"Passed capacity bounds and {round_trips} radix round trips; legacy layout 72, full layout 126, historical shared-triplet repack 72. No migration or hardware proof."
)
