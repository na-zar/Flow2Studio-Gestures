# Standalone gesture recognizer (flow-t72)

`firmware/gesture-engine.h` and `.c` implement a pure, bounded C recognizer.
They do not read hardware, execute actions, issue HID reports, implement OEM
repeats, or read/write settings. The upstream runtime and storage are unchanged;
the engine is not integrated into a firmware image. No hardware was accessed or
flashed for this work.

## Caller contract

Allocate one `ge_state` and successfully call `ge_init` with `ge_defaults()` or
a validated configuration. Pass millisecond `uint32_t` timestamps to
`ge_sample` and `ge_tick` in chronological order, modulo 2^32. Equal timestamps
are allowed. The caller must service/reset the engine within every 2^31 ms
(about 24.8 days); reverse timestamps and longer unobserved intervals are outside
the contract. All elapsed-time comparisons use unsigned subtraction, including
tap deadlines and arm expiration across rollover. Calls must be serialized;
the API does not provide interrupt locking.

`ge_sample(state, now, position, zone, fn)` accepts coordinates 1..50, zones 0..2
and Fn 0..1. Decreasing coordinates mean up, increasing coordinates mean down.
The adapter must map raw coordinates to this convention and validate any wider
raw value before narrowing to `uint8_t`. The adapter supplies zone and Fn;
the recognizer does not read zone boundaries or keyboard layers.

`ge_tick(state, now, zone, fn)` services deadlines and context changes without
pretending a new sample arrived. Call it regularly for timely delayed taps;
there is no required tick frequency for correctness. With no calls, nothing
is emitted. The next tick or sample can infer a past release, deliver one late
tap, or expire an old arm. Missing ticks never extend a deadline.

Each call returns one `ge_event` by value. `GE_NONE` means no event (its metadata
is unspecified). Other events carry the captured zone and Fn, not a current
action ID. Feed the return value into a separate action resolver/executor.
There is no output queue to overflow: a pending tap can be delivered only
while starting a new contact, whose first sample cannot also emit a swipe or
long press. The second candidate consumes the pending tap before recognition.

Zone and Fn are captured on the first sample. Any observed mismatch while
a contact, pending tap, or arm exists cancels the entire recognition sequence
before delivering events, even if a tap deadline has passed. Tick callers must
supply the selected logical zone and Fn, retaining the captured zone when
there is no current coordinate. A boundary crossing on an active contact is a
zone mismatch and cancels it; cross-zone swipes are deliberately unsupported.
Profile/zone-map changes, sleep, disconnection, test mode, or other policy
changes should explicitly call `ge_cancel`, including changes that preserve
the numeric zone and Fn. Changes never presented to the API cannot be detected.

`ge_cancel` immediately clears pending taps and alternate arms. An existing
contact is drained: subsequent samples are ignored and refresh the last-sample
time until a gap proves release. It cannot become a new tap or long press just
because the caller canceled. Invalid coordinates, zones or Fn also cancel and
drain the offending sample's contact. A sample that changes context is consumed,
not treated as the start of a new gesture. Once the drain sees release, a fresh
contact can capture a different valid context. Already returned events cannot
be retracted; clearing a separate executor's queue is the caller's job.

## Exact recognition rules

Defaults are a 45 ms release gap, 20 ms minimum measured tap duration, 650 ms
long-press threshold, 275 ms double-tap window, 2,000 ms alternate arm, seven
units of allowed stationary drift, and eight units of swipe displacement.

* **Contact/release:** consecutive sample gaps of **at most** `gap_ms` belong
  to the same contact. A gap **greater than** `gap_ms` proves release. Duration
  is the last sample timestamp minus the first; silence does not add duration.
  A solitary sample cannot satisfy the default tap minimum. The same release
  inference runs on ticks and before processing a new sample.
* **Tap:** a stationary, unconsumed contact with measured duration
  `tap_min_ms <= duration < long_ms` schedules a tap. Its deadline is
  `last_sample + double_ms`, so the default 275 ms delay includes release
  detection, rather than adding another 45 ms. Delivery occurs on the first
  eligible call **at or after** that deadline. A tick never promotes silence
  into a long press, including when its timestamp crosses `long_ms`.
* **Long press:** only an actual sample on a continuous stationary contact can
  emit `GE_LONG_PRESS`, at `now - first_sample >= long_ms`. It fires once.
  Ticks never emit it, even within the release grace period. A fired long press
  suppresses subsequent taps and swipes on that contact.
* **Drift:** track min/max coordinates for the whole contact. Once
  `max - min > drift_units`, the contact is permanently ineligible for tap or
  long press, even if it returns to its start. Seven units peak-to-peak are
  stationary by default; eight are not. No velocity or sample-history heuristic
  is used, so recognition does not depend on sample frequency while gaps remain
  within the continuity limit.
* **Swipe:** on a live sample, displacement from the first coordinate
  `>= swipe_units` or `<= -swipe_units` emits one down or up event. No minimum
  speed or duration is imposed. A range-only excursion can disqualify a tap
  without reaching swipe displacement. Swipe recognition takes priority if a
  single sample also crosses the long-press threshold. A swipe consumes that
  contact; further motion and direction reversals produce no more events.
  This deliberately differs from upstream repeat/scroll handling.
* **Double tap:** a second contact starting after inferred release but
  **strictly before** `first_last_sample + double_ms` consumes the pending
  first tap immediately. Starting exactly at the deadline delivers the first
  tap and starts an independent contact. A valid stationary second tap arms
  alternate swipe recognition only when that second contact releases. It emits
  neither a tap nor a separate double-tap action.
* **Held/failed second tap:** a held stationary second contact emits one long
  press on a live sample at the threshold; the first tap remains consumed and
  no arm is created. A swiping second contact emits an ordinary swipe and
  creates no arm. A too-short or drifting second contact discards the pair.
  Cancellation also discards it. None of these paths resurrects a late first
  tap. A held second contact that releases at a measured 649 ms is still a valid
  tap with default timings; 650 ms live recognition is a long press.
* **Alternate arm:** its origin is the logical second release time,
  `second_last_sample + gap_ms + 1`, independent of when a call notices release.
  It is valid while `now - origin < arm_ms`. The next swipe before expiry emits
  `GE_ALT_SWIPE_UP` or `GE_ALT_SWIPE_DOWN`, consuming the arm. A later swipe is
  ordinary, including when the contact began before expiry. At exactly 2,000 ms
  the arm is expired. Stationary contacts begun while armed produce no taps or
  long presses and leave the arm in place until expiry or a swipe. Such a
  contact remains ineligible for tap/long after expiry, preventing an unexpected
  late stationary action. Cancellation or context mismatch clears the arm.

## Configuration and memory

`ge_config_valid` rejects null configurations, `gap_ms` outside 1..1,000,
zero `tap_min_ms`, `tap_min_ms >= long_ms`, and `long_ms`, `double_ms`, or
`arm_ms` outside `(gap_ms, 60000]`. Drift must be strictly less than swipe
displacement, which must be at most 49. Zero drift is valid. These constraints
bound intervals and ensure release can be detected within the double/arm
windows. They do not guarantee a particular human interaction is comfortable.

Successful `ge_init` copies configuration and clears all recognition state.
An invalid configuration returns zero and leaves state unchanged. Use init only
at a known release boundary: resetting mid-contact intentionally forgets drain
history. For a policy cancellation mid-contact, use `ge_cancel` instead.
Do not mutate fields directly. Valid initialized state and nonnull state
pointers are API preconditions.

Measured with Apple Clang 21.0.0 on arm64 macOS, and independently checked using
Clang's Cortex-M3/Thumb record layouts:

* `sizeof(ge_state) = 36` bytes, alignment 4, including its configuration.
* `sizeof(ge_config) = 12` bytes, alignment 2.
* `sizeof(ge_event) = 3` bytes, alignment 1.

There is no heap, recursion, global mutable state or per-contact allocation.
Every call does constant bounded work. Stack use and final linked firmware
size must be rechecked with the eventual integration toolchain.

The existing `Touch` state is 304 bytes on Cortex-M3. Model RAM reservations
are 592 bytes (68), 584 bytes (84), and 536 bytes (100). Adding 36 bytes without
changing the existing state would total 340 bytes, leaving at least 196 bytes
in the smallest reservation. This is a layout feasibility check, not an
integration claim: the integrator must place state in the reserved region,
update its reservation assertion, and keep the image's no-`.data`/`.bss` rule.
The standalone engine declares no writable globals. With the ARM flags below,
object inspection measured 708 bytes of `.text`, zero `.rodata`, zero `.data`
and zero `.bss`, with no undefined symbols (including no memcpy or memset
helpers). ARM unwind metadata may still be emitted and is discarded by the
existing linker script; this object measurement is not a final image size.

## Reproducing host verification

Run from the repository root. Generated executables and objects go outside the
source tree. The deterministic test program checks 3,180 returned events plus
configuration assertions, covering threshold sweeps, equality boundaries,
timer rollover, missing ticks, silence, held second taps, drift/reversal,
single-fire swipes, arm expiry during a contact, captured metadata, context
changes, invalid input, drain behavior and no late tap after cancellation.

```sh
clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 \
  tests/gesture-engine.c firmware/gesture-engine.c \
  -o /tmp/flow-t72-gesture-tests
/tmp/flow-t72-gesture-tests

clang -std=c11 -Wall -Wextra -Werror -pedantic -O1 -g \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  tests/gesture-engine.c firmware/gesture-engine.c \
  -o /tmp/flow-t72-gesture-sanitize
/tmp/flow-t72-gesture-sanitize

clang --target=arm-none-eabi -mcpu=cortex-m3 -mthumb -std=c11 -Os \
  -ffreestanding -fno-builtin -fno-unwind-tables \
  -fno-asynchronous-unwind-tables -Wall -Wextra -Werror -pedantic \
  -c firmware/gesture-engine.c -o /tmp/flow-t72-gesture-arm.o
```

Host tests and cross-compilation establish recognizer behavior and object
portability for those flags. They do not establish sensor cadence/coordinate
direction, release accuracy on real hardware, OEM action execution, persistence,
full firmware fit, or hardware acceptance. The future adapter must remove or
bypass upstream recognition where necessary to prevent duplicate actions;
it must not reinterpret these one-shot events as OEM action repeats.
