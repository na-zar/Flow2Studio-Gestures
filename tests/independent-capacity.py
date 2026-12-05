"""Exact bounds for the selected mapping shape; no storage or hardware access."""
from itertools import product

actions = [i for i in range(340) if (
    (i <= 10 and i != 8) or 68 <= i <= 179 or 288 <= i <= 295 or 320 <= i <= 339
)]
assert len(actions) == 150
positions = [(profile, zone, fn, gesture)
             for profile in (1, 2, 3)
             for zone in range(profile)
             for fn, gesture in product(range(2), range(6))]
assert len(positions) == len(set(positions)) == 72
boundaries = [(a, b) for a in range(15, 86) for b in range(30, 86) if b >= a + 15]
assert len(boundaries) == 1596


def minimum_bytes(states):
    return ((states - 1).bit_length() + 7) // 8


states = len(actions) ** len(positions) * 71 * len(boundaries)
assert (states - 1).bit_length() == 538
assert minimum_bytes(states) == 68
assert minimum_bytes(states) * 2 == 136 > 72
largest_profile_states = len(actions) ** 36 * len(boundaries)
assert minimum_bytes(largest_profile_states) == 34
records = [((12 * n + (n - 1) + 2 + 1) // 2) * 2 for n in (1, 2, 3)]
assert records == [14, 28, 40]
assert 2 + sum(records) + max(records) + 2 == 126
print("Passed: 72 distinct mappings; dense payload minimum 68 bytes, two full payloads 136, comparable journaled format 126. No physical region, durability or general impossibility proof.")
