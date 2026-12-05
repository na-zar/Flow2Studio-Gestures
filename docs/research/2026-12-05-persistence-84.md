# MODEL84 persistence: ownership, physical backend and open gates

2026-12-05 · flow-18v · research only. Product contract: PRODUCT.md and
ADR 0003, including all three profiles and 72 independent assignments. The
rejected Fn-sharing proposal in ADR 0002 is not a fallback recommendation.

## Result

**No additional persistent region is established as safe to allocate. There is
also no proof that fully independent mappings are impossible.** The important
new evidence is below the 72-byte reservation: MODEL84's OEM logical EEPROM
is a 4096-byte SRAM mirror backed by an external serial-flash-style snapshot
and append journal. A two-byte logical write can erase the entire first
**64 KiB external block**. The inspected backend has no redundant snapshot
before that erase. Readback through `A_RAW_READ` reads SRAM, not physical flash.

Consequently, the raw-write assumptions used by
`tests/gesture-storage-model.c` are **not established and in material parts
contradicted by the actual implementation**. Those host tests remain useful
conditional algorithm tests; they are not hardware persistence safety evidence.
Adding room for the 126-byte evaluated layout would not fix this backend.

The coordinator added `tests/gesture-storage-mirror.c`, a deterministic
counterexample using the actual included `nv_write_bytes` helper and a
mirror-first failing-write mock. It demonstrates a failed write changing RAM,
an identical retry reporting success without backing IO, and loss after a
modeled reload. It is not full OEM/SPI execution or hardware proof.

The best further allocation investigation is an independently owned erase block
on the external storage, **if one exists and its ownership can be proved**.
The next 64 KiB-aligned address is only a search candidate, not an allocation.
The chip model, actual density, other firmware owners and bootloader behavior
are not established here. No hardware probe or access was performed.

## Provenance and reproducibility

The original upstream checkout was inspected read-only.
Its HEAD was verified as
`ee11eeb92d925462991270da06c0dc09e1cbf0d9`.
Public source permalink base:
[BagaT2K/Flow2Studio at the inspected commit](https://github.com/BagaT2K/Flow2Studio/tree/ee11eeb92d925462991270da06c0dc09e1cbf0d9).
This source-only derivative's starting commit was
`7cd26d9f6470f6ce8af3ca1d153ddcacab4d5d94`.

| Input identity | SHA-256 |
| --- | --- |
| Normalized factory 84 USB 0.14, 262144 bytes | `055a948fce8e27308b145484e2d3f166f09d1bd4ab7e48267235cbb21c70f196` |
| Studio 0.9 base, source-pins/model metadata identity | `081377a54f108a0a538d2a84aa7bcba5fd0cee8541c2fc71727cd8cbc9bb1ea0` |
| Local Studio 0.10 image, overlay and model-catalog identity | `cc291285a9ec2e800d39511e675ef5cd48dac3aab4cf0c17b52af9b901d9973b` |
| `firmware/source-pins.json` | `fe30c9e20b395d731f09a82eadd8007010928ac3f1368529c02af972f62b461e` |

The 0.9 base identity was checked by reversing the pinned overlay **in memory
only**, then hashing; no base image was emitted. Factory and Studio 0.10 bytes
were directly compared over the raw/backend, reset/default, keymap/macro, VIA
reset/init and SPI transport ranges below: all five ranges are unchanged.
The block-wrapper hooks themselves are outside those comparison ranges.

`persistence-84-evidence.json` records file hashes, those comparisons, protected
logical offsets and the direct-branch inventory. Reproduce its structural facts:

```sh
python3 scripts/inspect-storage-layout.py /path/to/pinned/Flow2Studio
```

The helper checks the upstream commit, model metadata, factory and Studio image
digests, and the pinned patch-source digest. It never imports or executes
upstream Python, downloads anything, accesses devices, or emits firmware,
patch bytes or instruction listings. It uses an automatically removed private
temporary ELF container for the existing LLVM disassembler. The research used
the Command Line Tools LLVM and Python standard library; the default Python
did not contain Capstone. No tool/dependency installation was performed.

Addresses below are authored analysis anchors, not copied OEM instructions.
`0x0800....` identifies code in the normalized app image. `E+...` identifies
logical EEPROM offsets. `S+...` identifies serial-storage command offsets.
These are three different address spaces; `S+0x10000` is not CPU flash address
`0x08010000`.

## Logical 4096-byte ownership

| Logical interval, end exclusive | Ownership and evidence |
| --- | --- |
| `E+[0x0000,0x0028)` (40 bytes) | OEM settings and VIA metadata. Scalar accesses/default initialization at `0x080067e8..0x08006904`; VIA validity bytes at `0x24..0x26`, VIA state byte `0x27` at `0x080089a8..0x08008a24`. Semantics of every prefix byte are not reconstructed; none is allocated as spare. |
| `E+[0x0028,0x0460)` (1080 bytes) | Six keymap layers, 90 positions per layer, two bytes each. Formula at `0x08007cfe`; row/column/layer accesses and buffer bounds at `0x08007d10..0x08007e1a`. Includes physical Fn layers, not just touch mappings. |
| `E+[0x0460,0x1000)` (2976 bytes) | Macro buffer: reported capacity `0xBA0` at `0x08007e1e`, read/write bases at `0x08007e24/0x08007e52`, clear loop at `0x08007e7a`. Last byte `E+0xfff` gates macro invocation at `0x08007e94`; it is not spare. |

These intervals cover all 4096 logical bytes. This is an ownership map of the
exposed layout, not a claim that every prefix byte or every stored macro byte
has a value in use on a particular keyboard. Empty macro contents do not
reduce the promised macro capacity or release their addresses.

The six unpopulated matrix positions are `61,78,79,80,82,83`. Across six
layers they yield exactly `6 * 6 * 2 = 72` bytes. The current overlay reserves
all of them. `nv_offset(i)` is:

`40 + floor(floor(i/2)/6)*180 + holes[floor(i/2)%6]*2 + (i mod 2)`.

The existing `touch_eeprom_read` hides these addresses as zero, and
`touch_eeprom_write` skips them. The mapped addresses are unique, confined to
keymaps, and recorded in the evidence JSON. There are no additional MODEL84
matrix holes beyond that reservation. MODEL68's 80 bytes and MODEL100's 80
bytes do not enlarge MODEL84. The helper intentionally inspects only MODEL84.

The 126-byte whole-profile-plus-redo format exceeds this reservation by 54
bytes. ADR 0003's lower bound remains relevant: 68 bytes for the dense payload
before identity, integrity, state and recovery metadata; at least 136 bytes for
two complete payload copies. Neither arithmetic bound alone decides whether
another algorithm or another proven physical region can satisfy the contract.

## Actual translation and physical operations

| Code entry / range | Authored interpretation and concrete bounds |
| --- | --- |
| `0x080072e4`, `0x080072ee` | OEM block read/write adapters swap argument order and tail-call `0x08007388` / `0x08007430`. Touch overlay replaces these two adapters with protected wrappers. |
| `0x08007388..0x080073b0` | Raw read checks offset plus length against 4096 and copies from SRAM base `0x20002548`. No physical read, status poll or journal verification. |
| `0x08007430..0x08007508` | Raw write compares against SRAM. Equal contents return success without physical access. Changed contents are copied into SRAM **before** backing acquisition or programming. It then appends records for chunks of at most five payload bytes. |
| `0x080072f8` | Clears the 4096-byte mirror; sets the RAM append cursor at `0x20003548` to `0x1008`. Session-state byte is at `0x2000354c`. |
| `0x08007318`, `0x08007334` | Nested session bookkeeping. The lower open/close stubs at `0x080075fa/0x0800760e` return success; this is not a hardware mutex or durability barrier. |
| `0x08007418` | Calls compaction when append cursor reaches `0x2000`. Every changed raw write consults this path; small logical writes are not physically isolated. |
| `0x080073b0..0x08007418` | Compaction: erase backing block, write 512 eight-byte units of the entire RAM mirror at `S+0`, calculate/write an eight-byte snapshot hash at `S+0x1000`, then reset append cursor. No second snapshot/alternating block is selected in this path. |
| `0x08007508..0x080075f0` | Startup recovery: initialize mirror, initialize serial backend, read snapshot and hash, replay eight-byte append records from `S+0x1008` up to `S+0x2000`. Invalid snapshot hash clears the mirror; malformed journal can trigger compaction. No independent old snapshot is consulted. |
| `0x08007612`, `0x08007642` | Read backing units via `0x080077ee`, then complement each stored word into its logical representation. |
| `0x08007648`, `0x080076ac` | Complement units and program via `0x0800782a`, in bounded temporary chunks. These routines do not add a transactional storage replica. |
| `0x080075fe -> 0x080077b4` | Calls erase with serial offset zero. Erase routine checks 64 KiB alignment, issues block erase and polls completion. The conventional nonnegative address guard allows aligned addresses below `0x70000`; this is a software bound, not a measured chip density. Its unsigned addition is not a general overflow-safe range proof. |
| `0x080077ee`, `0x0800782a` | Addressed serial read and page program. Program is split at 256-byte boundaries, with busy polling and write enable. These are serial-flash-style operations, not stores into `0x08000000` app flash. |
| `0x080076c0..0x08007750`, `0x08009270..0x08009424` | Serial select, addressed transfer, status, busy wait and SPI transport. Select identifier `0x4000080c`; three address bytes are sent. A command transport is not chip identification. |

The transport transmit/receive adapters at `0x080093d0/0x080093e4` call
their peripheral routines and return a constant success status. The higher
addressed-command code therefore does not expose a rich peripheral-error
contract. Busy timeout, invalid select/address and backend failures can be
reported, but success does not mean an independently verified payload. The
raw bounds comparison uses offset-plus-length arithmetic; its calling
conventions and caller bounds must be retained rather than treating it as a
general overflow-safe validator for arbitrary inputs.

The snapshot occupies `S+[0,0x1000)` with its hash at
`S+[0x1000,0x1008)`. The append area `S+[0x1008,0x2000)` has 511
eight-byte record positions. Each record contains three metadata/address bytes
and up to five payload bytes. Data is complemented on physical read/write, so
an erased physical record corresponds to a zero logical terminator. Snapshot
hash checking does not provide per-record journal integrity or atomic record
publication. A torn header or data program is not covered by the host model.

The first block's **erase footprint is `S+[0,0x10000)`**, including the 56 KiB
after the current 8 KiB snapshot/log. That tail is not an independent durable
region: any compaction, EEPROM erase or recovery-triggered compaction erases
it. Keeping data there requires replacing the erase/compaction architecture,
not simply changing an offset or extending the touch wrapper.

## Relevant caller inventory and wrapper bypasses

The evidence JSON lists every direct `BL`/`B.W` incoming site found by LLVM
for the named entries, including the scalar access/update adapters. Important
end-to-end paths follow. Call sites refer to the factory image; the unchanged
backend ranges support their relevance to the pinned Studio image as well.

| Owner or trigger | Path / anchors | Protection and error implications |
| --- | --- | --- |
| Settings reads and updates | `0x080067fe..0x08006904`, lighting/config paths around `0x08007898..0x0800793c` -> scalar byte/word/dword helpers at `0x080071b8..0x080072dc` -> block wrappers -> raw backend | Ordinary scalar helpers ultimately use the protected wrappers. Several scalar callers discard raw status or return a default scalar; no global recovered-storage state is established. Prefix semantics are partially identified only. |
| Physical key reads/writes | `0x08007d10/0x08007d3c` -> byte read/update (`0x080071b8/0x08007288`) -> wrappers -> raw | Two keycode bytes can be separate logical writes. No keycode-level transaction follows from the adapter. |
| Key buffer read/write | `0x08007daa/0x08007dd8`, VIA calls `0x08008c82/0x08008c98` -> scalar helpers | Overlay hides/skips the 72 holes. No extra keymap capacity can be taken without changing this map or reducing capacity. |
| Key reset | `0x08007d66` iterates six layers, six rows, 15 columns; factory lookup `0x0800538c`, writes `0x08007d3c`; incoming `0x08008a32`, `0x08008c0a` | This ordinary reset traverses wrappers and skips protected bytes. That does **not** describe the separate full EEPROM erase path. |
| Macro read/write/clear | `0x08007e24/0x08007e52/0x08007e7a`, VIA sites `0x08008c4a/0x08008c60/0x08008c66` -> scalar helpers | Clear covers every logical macro address through `0xfff`. Taking macro bytes silently would collide with valid full-size data and this clear loop. |
| Macro playback | `0x08007e94` checks `E+0xfff`, scans from `E+0x460`; stream callback `0x08007ce8` -> byte read | Last-byte validity guard is functional. Macro occupancy cannot be inferred from trailing zeros alone. |
| VIA validity/reset/init | `0x080089a8/0x080089d0`, `0x08008a24`, `0x08008a44`; reset incoming `0x080068e6/0x08008a5c/0x08008c20` | VIA reset changes validity/state, resets keys and clears macros via wrappers. Initialization may run this if metadata is invalid. This is distinct from backend erase. |
| Full EEPROM invalidation / reset key | `0x08003844` and key dispatcher `0x080056a8` -> `0x080067e8` -> `0x080072e0` -> `0x08007354` -> backing erase; invalidity word subsequently written at `E+0` | **Bypasses protected write wrapper** for erase and RAM clearing. Touch records can be lost even when ordinary key reset preserves holes. `0x080056a8` is the reset-key branch associated with keycode `0x7c03`; later boot/default behavior must be handled explicitly. The lifecycle trigger of the other caller, in the state machine at `0x08003810`, is not fully identified. |
| Settings defaults | Startup `0x080069e0` -> `0x080068f8` -> `0x08006868` -> backend erase, then scalar defaults/VIA reset | Startup on invalid settings can destroy the entire reservation. Whole-EEPROM erase status is not propagated as a capability/recovery fence. |
| Startup recovery | `0x080069a4` -> `0x080072dc` -> `0x08007508` -> SPI init/read/replay/possible compaction | Startup caller does not turn backend failure into an explicit read-only recovery state. Bad snapshot and repair can alter data before the touch loader executes. |
| Touch profile save/recovery | `touch-storage.inc` raw helpers -> `A_RAW_READ=0x08007388`, `A_RAW_WRITE=0x08007430`; distributed two-byte state/profile/redo writes | Intentionally bypasses hiding wrapper, but inherits RAM-mirror semantics, destructive compaction, and ambiguous failures. Redo/home/state/commit words are not separate physical failure domains. |
| Desktop resetAll / resetKeys | Pinned `mac/FlowTransport.m` reads/backups, writes key and optionally macro buffers/settings | This is a host sequence with rollback attempts, not an atomic device reset. It differs from full OEM erase and cannot prove preservation under that erase. |
| Firmware update / restore | Pinned `mac/FlowFirmware.m`, `FlowFlashCore.h`, `FlowDFUWire.h` | Host addresses the CPU-flash range and model-catalog changed pages. No serial-store backup or preservation contract is established by those files. See below. |

For physical erase there is one discovered direct chain:
`backing_erase -> spi_block_erase -> spi_addressed_command`.
The only discovered direct caller of `spi_block_erase` is `0x08007602`;
the only discovered direct addressed-command sites are erase at
`0x080077da`, read at `0x0800781a`, program at `0x0800787e`.
Compaction invokes backing erase at `0x080073b2`; full erase invokes it at
`0x08007366`. These are shared by all logical owners above.

**Coverage limit:** this is a direct-branch inventory and manual interpretation
of the relevant paths, not a fully recovered control-flow graph. LLVM also
decodes data pools; decoded search hits were treated as leads and relevant
paths inspected locally. Indirect calls, function-pointer tables, arbitrary
SRAM aliases, alternate firmware, boot ROM/bootloader and a separate radio
controller remain outside an exhaustive ownership proof. In particular, no
claim is made that no other processor can use the serial chip. The source
patch recipes also directly manipulate some mirrored settings in SRAM; wrapper
interception is not a universal ownership boundary for all memory accesses.

## Atomicity and failure contract: what changes

1. **Readback is mirror verification.** `raw_read` never reads serial flash.
   The touch journal's write/read/compare sequence confirms RAM equality only.
   Busy-clear polling is useful completion signaling, but not physical data
   verification, power-loss atomicity or endurance evidence.
2. **Failure can change RAM.** `raw_write` copies the full requested span to
   the mirror before backing operations. A session, wait or program failure
   can return failure with the mirror already changed. A later retry with the
   same data can take the equality shortcut and return success without
   persisting the missing change. This contradicts the host mock's
   no-mutation-on-failure model.
3. **Two bytes become an eight-byte physical record.** The inspected code
   establishes neither old-or-new atomic record programming nor an independent
   publish marker/checksum for the OEM append record. Its parsing can accept
   a partial record whose header looks valid. A snapshot hash does not protect
   future append data.
4. **Compaction expands the failure domain.** It erases the first 64 KiB block
   before rewriting snapshot/hash. A power cut between erase and a valid new
   snapshot can lose previously acknowledged keymaps, macros, touch redo,
   state and home records together. No second durable source survives in the
   inspected algorithm. A higher-level redo inside that same EEPROM cannot
   recover erased data.
5. **Ordering is broader than a single raw span.** The whole RAM span is copied
   before chunk appends. Compaction snapshots that mirror, including bytes
   later than the current chunk. A successful compaction returns a special
   result that terminates further append work because the snapshot includes
   the request. A multi-byte raw write is not a series of independent durable
   byte commits. New code must not infer that ordering model from its loop.
6. **Reset is a separate destructive operation.** An erase/default path can
   remove the protected store without passing through the protected wrappers.
   Reset policy must cover recognized gesture data and corruption explicitly;
   preserving ordinary key-reset behavior alone is insufficient.

No hardware cut, simulated execution of the OEM backend, or electrical
durability measurement occurred. The compaction order yields a concrete
failure scenario; claiming a measured device failure would be incorrect.
Similarly, no claim is made that every successful ordinary append loses data.

The lower backend needed for a meaningful interrupted-save proof must specify:
physical identity and geometry; owned erase units; physically verified durable
completion; publication/tear granularity; explicit ambiguous-write status;
serialization with all settings/keymap/macro/reset callers; and recovery after
power loss during erase, program, append and compaction. It must retain a valid
old or new recoverable copy **outside the unit being erased** until publication
is verified. Merely adding a physical read to the current destructive
single-block compaction cannot supply that last property.

## Chip identification, provenance and update domains

The local code proves a serial flash command path with 256-byte program splits
and a 64 KiB-aligned block-erase operation. It does **not** establish a vendor,
part number or fitted density. In the traced path there is no JEDEC-ID or
SFDP query, no manufacturer/device comparison and no capacity-derived address
limit. The nonnegative erase bound below `0x70000` is not a 448 KiB or 512 KiB
chip identification. The raw read/program paths do not establish an owned
partition map for that range.

The pinned desktop DFU code expects response identity fields including
`0x3a50e980`, 262144 flash bytes and 36864 SRAM bytes, and names WB32. This is
an expectation in source, not an observed reply from the owner's board and
not proof of an exact WB32 part. It also says nothing about the external
serial chip. No primary chip datasheet is applied to an unidentified part.

Sources read on this date:

- [Pinned OEM14 source note](https://github.com/BagaT2K/Flow2Studio/blob/ee11eeb92d925462991270da06c0dc09e1cbf0d9/firmware-bundle/OEM14-SOURCE.md)
  identifies the official archive link and original 84 HEX filename
  `oe927_via_84-key keyboard_v14.hex`, with original-HEX SHA-256
  `6c3828b4371629c70d715e95627bb59441d7775f1ff04fd9d81c146ff4ca6eea`.
  That original HEX was not locally found or independently downloaded in this
  task. The normalized-image hash is verified; the HEX hash is attributed to
  this pinned note, not claimed independently recomputed.
- [Lofree update announcement](https://www.reddit.com/r/Lofree/comments/1nk4hy8/greetingseveryone_flow2_software_update_is_here/)
  and [linked archive](https://www.dropbox.com/scl/fo/a7zu8onrpgeuapown41qo/AMjPN18WHlTjf6q6UjqSaRE?rlkey=7xukp2egjgvg3ap8sieil8nmi&st=jntlv12t&dl=0)
  are provenance leads from that note; they were not independently fetched here.
- [OE928 68-key notes](https://github.com/seobaeksol/lofree-flow-spacefn-layout/blob/main/docs/firmware/flow2_firmware_notes.md)
  describe a WB32 DFU log and 256 KiB/36 KiB capacities, while explicitly
  retaining exact MCU identification as a future prerequisite. Those are
  secondary 68-key evidence, not MODEL84 identification.
- [QMK issue 26062](https://github.com/qmk/qmk_firmware/issues/26062)
  contains a user's reproduced Lofree support correspondence declining source
  and internal hardware documentation. It supplies no board identification.
- [FCC exhibit index / internal photos 8569954](https://fccid.io/2AC59-OE927/Internal-Photos/Internal-Photos-8569954)
  identifies OE927, but its title says FLOW 2-100. Search also surfaced an
  [RF report transcription](https://manuals.plus/m/51794058f4914ee8a758b3ba9e28c8d78e3b887334c4cba526489c3b9d221409)
  describing OE927 as FLOW 2-84, hardware OE927-VIA-V1. The exhibit index alone
  cannot resolve the label conflict or chip markings. Exa returned metadata;
  direct retrieval returned HTTP 403. **No PDF or board photograph was obtained
  or visually inspected.** The index-reported PDF hash
  `1229f95586fb998fac1430165fbd167de4c46f6109f1395330022e1d1324a418`
  is not a locally verified hash. Exact model/photo association, MCU marking
  and external flash marking remain open.

`OEM14-SOURCE.md` explicitly calls the binaries normalized full images with a
zero tail, not factory dumps, and excludes Flow 2 for Mac. The factory's last
nonzero byte is at file offset `0xf057`; its zero suffix starts at `0xf058`.
That is **not** the original HEX address extent, a free-space boundary or a
physical erase-state observation. The touch overlay already uses code near
`0x08014f00` and `0x08015000` (local overlay ends at file offset `0x169a2`).
The whole zero suffix cannot be offered as storage.

Pinned host DFU routines read `0x08000000..0x08040000` and request bounded
256-byte page erase/program transactions selected by model metadata. Those
256-byte host pages must not be confused with serial program pages or the
64 KiB serial erase footprint. Host full-image backups cover that CPU-flash
range, not a proven external EEPROM backup. The actual bootloader's code,
erase behavior, restore/mass-update domains, and access to external storage
are absent from this normalized app-image analysis. A changed-page allowlist
does not prove updater/bootloader preservation of a new region; a factory
image replacement could also clear any app-flash allocation represented by
normalized padding.

## Region candidates and decision gates

| Candidate | Evidence / constraint | Gate before allocation |
| --- | --- | --- |
| Existing 72 holes | Proven logical reservation; full. Its physical backend has shared destructive erase. | Independent codec plus recovery architecture; cannot claim durable two-byte writes. Keep live saves unavailable meanwhile. |
| Extra bytes in logical prefix or macro tail | No proven free ownership. All 4096 logical bytes assigned; macros own through `0xfff`. | Would require a justified format/capacity change, which is outside this contract. Do not silently consume these bytes. |
| `S+[0x2000,0x10000)` | Outside active journal span but inside the very same erased block. | Reject as an isolated region. Only a redesign of whole-block ownership/compaction could use it safely, preserving all OEM logical data. |
| External aligned blocks starting `S+0x10000`, `S+0x20000`, etc. | Alignment search candidates implied by command geometry; no fitted-capacity or ownership proof. | Identify exact chip and board/revision; obtain density/geometry/endurance docs and current complete ownership evidence for MCU, radio and updater. At least two independently erasable owned units are preferable for copy-on-write recovery. A second block cannot be called spare from this report. |
| Internal app-flash tail | Normalized zeros; overlay/code and update domain overlap. No physical partition, geometry or backend contract. | Exact MCU and erase geometry, bootloader/app update map and independent unowned erase-unit proof; code layout plus update/restore preservation policy. No address approved. |
| Host-only temporary development | Independent recognizer, UI and codec can progress locally. | Clearly mark as preview. This does not meet companion-closed onboard persistence and is not a substitute product scope. |

Finite next steps, in order:

1. Obtain the original 84 USB 0.14 HEX and vendor update manifest/guidance, verify
   their hashes and address records, and separate supplied body from padding.
   Resolve the exact OE927 photo association using the FCC family declaration
   and complete internal-photo exhibit; read the actual controller and serial
   memory markings. These are document investigations, not hardware probes.
2. Once parts are identified, use their manufacturers' primary datasheets to
   establish density, erase/program geometry, power-failure guarantees and
   endurance. Establish every owner of each candidate erase unit, including
   bootloader, separate radio firmware and all update/restore tools. If those
   owners cannot be inspected, record that boundary; no allocation follows.
3. Choose one concrete architecture: (a) a proven separate external allocation
   with transactional copies and explicit reset/update policy; (b) a complete
   crash-consistent replacement of EEPROM backing that preserves the existing
   4096-byte layout and all capacities, using proven extra erase units; or
   (c) a formally specified compact in-reservation algorithm only if its lower
   durable-storage prerequisites can actually be supplied. Do not substitute
   Fn sharing or claim 126 > 72 disproves all algorithms.
4. Model the **actual** failure domain: torn program records, partial page
   programming, whole-64-KiB erase, interrupted compaction/recovery/reset and
   RAM-first ambiguous failures. Prove untouched keymaps/macros and recovery
   across all stages; define physical verification and retry behavior. Then
   address schema/model fencing, legacy writers, migration and downgrade.
5. If documents cannot establish the remaining hardware facts, present a
   separately bounded evidence-acquisition proposal to the user. Hardware
   identification/readback, cut testing and any firmware installation require
   their own explicit scope and recovery plan; none is authorized by this
   report. Keep capability-gated onboard saves disabled until evidence closes.

## Verification boundary and authorship

Prepared in the dedicated T3 research child for flow-18v, using
gpt-6.1-sol, shell/source reads, Python hashing/structural analysis, private LLVM
disassembly, and native Exa search/fetch. The PDF skill was consulted for the
FCC-photo lead, but access failed before any PDF was obtained. No independent
reviewer or subagent was invoked. No upstream preparation/build script was
executed; no OEM bytes/listings or generated firmware are included in this
repository. No hardware enumeration/access, DFU, flash, application launch,
service/config changes, tracker mutation, push or PR occurred.

The inspection helper completed against the pinned local files; unchanged
backend comparisons all passed. Verification is source/image static evidence,
not an OEM-backend execution test, firmware build, physical readback or power
cut test. Product independence is user-approved; no region allocation,
hardware compatibility or firmware installation is approved by this research.
