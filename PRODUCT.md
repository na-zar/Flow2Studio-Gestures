# Flow2Studio Gestures

An independent, local keyboard configurator for standard Lofree Flow 2 models,
starting with the owner's 84-key keyboard. Configure purposeful touch gestures
without requiring an account, cloud service, or AI provider.

The intended onboard gestures are tap, one long press, and double tap to arm a
second bank for the next swipe. Recognition and supported shortcuts should work
with the companion closed. Mac scripts require an explicit host integration.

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
