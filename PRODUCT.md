# Flow2Studio Gestures

An independent, local keyboard configurator for standard Lofree Flow 2 models,
starting with the owner's 84-key keyboard. Configure purposeful touch gestures
without requiring an account, cloud service, or AI provider.

The intended onboard gestures are tap, one long press, and double tap to arm a
second bank for the next swipe. Recognition and supported shortcuts should work
with the companion closed. Mac scripts require an explicit host integration.

The user chose **fully independent mappings** on 2026-12-05. Every profile,
zone, and physical Fn context must have separate assignments for tap, long
press, ordinary swipe up/down, and armed alternate swipe up/down. The three
existing profiles (one, two, and three zones) remain intact. Across their six
zones and two Fn contexts, this requires 72 independently assignable action
values. Long press and alternate swipes must not alias the opposite Fn bank.

This product decision resolves the earlier sharing proposal. It does not prove
that the current 72-byte protected storage can support the expanded persistent
format, or approve using another EEPROM/flash region. Establish the real memory
ownership and durability contract, worst-case bounds, recovery and migration
before enabling onboard saves. Host-tested independent assignments and preview
controls must remain clearly distinct from actual keyboard support.

Provisional interaction defaults are a 275 ms single-tap delay, one long-press
event, and a two-second one-shot alternate-swipe window. These are engineering
starting points for physical validation. Fn, zones, timing, interruption, and
cancellation must have documented behavior.

The first shipped development stage is source-only. It includes no firmware
images and cannot install or restore firmware. It may configure an already
compatible keyboard using existing capabilities. A portable recognizer being
tested on a computer is not an installed keyboard feature.

Success means the user can understand the connected device, edit supported
settings, distinguish local changes from keyboard-confirmed state, and recover
from failed operations. Unsupported advanced settings must be visible as
unavailable rather than appearing to save.

Publishing source is authorized. Firmware flashing is a separate decision after
a concrete image, compatibility evidence, backups, and recovery plan exist.
