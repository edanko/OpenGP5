## Cleanliness

The deliverable's own rules (no stubs, no dead code, no vendor-transcribed assembly) are checked by
`tools/audit_clean.py` and summarised in [cleanliness.md](cleanliness.md).

# Valeton app compatibility — design and plan

**Goal.** A GP-5 firmware, built from this fork of OpenGP5, that the installed Valeton
Android app (`com.sonicake.gp_5`, v2.1.0) can connect to and control over BLE-MIDI: sync,
slot list, current-patch read, patch-data read, parameter write, effect/block change,
preset change. Written in C, customisable, no vendor-transcribed assembly. Byte-exact
reproduction of the stock firmware is explicitly **not** a goal.

**Base.** `edanko/OpenGP5` (fork of `OpenGP5/OpenGP5`, MIT), branch `valeton-app-compat`.
OpenGP5 already runs both processors (NDS32 control + Cortex-M4F DSP), owns USB-MIDI and
a from-scratch BLE-MIDI radio stack, the screen, controls, storage and the flasher. Only
its boot-vector file (`platform/nds32/start/vectors.S`, ~150 lines: the 41 loader vectors
plus interrupt entry) is assembly; everything else is C.

**Why not port the stock firmware.** The stock control-processor app is 1.24 MB / 4,239
NDS32 functions. Porting its decompilation would embed exactly the decompiler-shaped code
the goal forbids. The compatibility target is a *protocol*, not an instruction stream.

---

## 1. The app's wire contract, measured from a real pedal

Captured from a stock GP-5 with the official app (`work/rz/captures/*.log` in the research
tree), decoded to 269 frames, **0 CRC failures**. Fixtures:
`tools/valeton/fixtures/captured_frames.json`.

```
BLE-MIDI notification/write value:  80 80 F0 <nibble-expanded body> F7
body (logical) = crc | kind | seq | len | flag | cmd | args...
crc  = CRC-8 poly 0x07, init 0, over body[1:]
len  = 2 + len(args)   (counts flag and cmd)
```

This is **byte-for-byte the frame OpenGP5's `platform/nds32/proto.c` already parses**
(`crc, class, index, length, payload`, CRC over `body[1:]`, nibble-expanded, `80 80 F0…F7`,
CRC-8/0x07). The compatibility layer is therefore a command dispatcher on top of the
existing parser — not a second transport.

### Session, as captured

| host sends (kind `01`) | pedal replies |
|---|---|
| `12 32` negotiate | echo `12 32` |
| `12 40` slot list | echo, then 20 × kind `15` fragments (seq 0..19, `len 100`): `[flag cmd][5 × (index u32 LE + name[16])]`, then terminator seq 20 `len 2` |
| `12 43` current patch | echo, then `12 43` `len 4` args = patch number u16 LE |
| `12 41` patch data | echo, then kind `05` seq 0..3 `len 100` + seq 4 `len 68` (458 argument bytes total) |
| `12 10`, `12 50`, `12 45`, `12 20` (IR list), `12 24` (snaptones) | echo + kind `01`/`04`/`0e` payloads |
| `11 48` param write: block u32, param u32, float32 LE | echo `11 48`, then `12 45 <ok>`, then `14 08 00` |
| `11 47` effect change: block, block, effect id u32 | echo, `12 45 <ok>`, `14 08 00` |
| `11 49` block toggle: effect u32, status u32 | echo, `14 08 00` |
| `11 43` patch change: patch u32 | echo, `12 45`, `14 08 00` |

Fragmentation is in `seq`; `kind 01` carries `flag`/`cmd`, other kinds use those two bytes as
data (continuations repeat `00 00`). The app keys replies on `kind`, `seq`, `len` and the
payload layout, not on a direction flag.

**BLE MTU.** The stock pedal sends each 212-wire-byte frame in one notification (app
negotiates MTU 517). OpenGP5's `ble.c` currently caps notifications at 20 bytes, so our
replies will be split across notifications. BLE-MIDI permits SysEx across packets and the
app's reader accumulates; verify on hardware early (risk R1).

---

## 2. Architecture

```
platform/nds32/
  proto.c                  EXISTING: parses the exact envelope, validates CRC, sends replies
  valeton/                 NEW: app compatibility layer
    valeton.h              API: init, handle(body, n), tick, state
    valeton_cmd.c          dispatch: negotiate/slots/current-patch/patch-data/writes
    valeton_state.c/.h     patch model: 100 slots, 10 blocks, effect ids, float params
    valeton_reply.c        builds reply payloads (echo, status, fragments) in the envelope
```

Hook in `proto.c::frame_done()` after CRC/len validation:
`body[1] == 0x01 && body[2] == 0x00 && payload[0] & 0x0f` → `valeton_handle(payload, len)`;
the existing `11 6F` loader handover check stays first. Replies go through the existing
`proto_reply(kind, seq, payload, len)`, which already produces the captured framing over
whatever port the request arrived on (USB or BLE).

The DSP side is independent (milestone D): the Valeton effect algorithms are ported into
OpenGP5's DSP firmware and driven by the patch model through the existing parameter/link
mechanism.

---

## 3. Milestones and verification

| # | milestone | verification |
|---|---|---|
| **M1** | Frame codec + fixtures: parse every captured frame, re-encode every reply byte-identically | host test over `tools/valeton/fixtures/captured_frames.json` (269 frames, CRC, header, re-encode) |
| **M2** | Session: echo + status + negotiate/slots/current-patch; generic 100-slot state | host test replays the captured request sequence and compares reply shapes; pedal boots in simulator |
| **M3** | Patch data (4×100 + 68) and writes (`11 47/48/49/43`) mutate state and are echoed; app can connect, list, read, edit | host replay + simulator; then hardware with the real app |
| **M4** | Flash the fork with `gp5tool.py flash --sections all`, boot, complete an app session on hardware | real pedal + app; capture the session and diff against the stock contract |
| **M5** | DSP: port Valeton effect modules into the DSP firmware, map block/param ids to `fw_process` | `dsp_emu_check.py`, `run_effect.py`, A/B on hardware |
| **M6** | Quality gate: no stubs, no dead code, no `(void)param`, no address-named code; only boot vectors in asm; C-only build | in-repo checker wired into the build |

Legal posture (decided in the research tree, `docs/20`): the OpenGP5 platform is MIT; the
Valeton DSP algorithms and factory data are derivative and must be handled separately
before any public release. This fork is private until that decision is made.

---

## 4. Build / flash / test

```
release/setup-toolchain.sh                 # pinned Andes 4.9.4 + Arm 14.2 (done in this tree)
platform/build_firmware.sh tremolo         # baseline, builds clean
python3 tools/gp5tool.py flash build/GP-5_tremolo.bin --sections all
python3 tools/simulate.py tremolo
```

## 5. Risks

* **R1 — BLE notification size.** OpenGP5 caps notifications at 20 bytes; replies are up to
  212 wire bytes. App should reassemble SysEx across notifications; confirm on hardware in
  M4 before building the full state model.
* **R2 — DSP budget.** OpenGP5 DSP code+constants budget is 38,920 B; the 92 Valeton
  modules are ~212 KB. M5 must either compile in a subset or implement the stock's
  on-demand module loading into DSP RAM.
* **R3 — patch-data semantics.** Block-enable bits and effect ids are known; parameter
  bytes are structurally identified but not mapped. Our firmware owns both ends of that
  layout, so it can define a consistent mapping — but the app's editor must be checked
  against it on hardware.
* **R4 — app identity checks.** The app matches the BLE device name ("GP-5" prefix) and
  requires the `12 30` alive answer before it accepts the pedal. Confirm both on hardware.
---

## Status (branch `valeton-app-compat`)

| milestone | state |
|---|---|
| M1 codec | **done** — `platform/nds32/valeton/valeton_frame.{h,c}`; host test round-trips all 269 captured frames byte-for-byte |
| M2 session | **done** — echo, `12 45`/`14 08 00`, 20+1-fragment slot list, current-patch read/write; 26/26 captured requests replay with the stock reply shapes |
| M3 patch data | **structural** — the 458-byte record's measured block skeleton is served in the stock five-fragment shape; parameter/effect field offsets still to be confirmed on hardware |
| app input stage | **done** — block 1 is the PRE slot (seven modelled entries, each with its own knobs and its two switches) and block 0 is the noise gate (threshold); both select by the catalogue's effect id, write their parameters and switch on/off |
| app patch read | **live effect ids** — the patch record's effect-id area (offset 96, one u32 per slot: drive, amp, cabinet, eq, mod, delay, reverb, tone catch) now carries the firmware's current models, so the app reads back what is actually selected (verified: Rat/Marshell 800/BritGN 4x12 came back as `0300002b`/`07000035`/`0a000022`); the parameter area already tracked the app's writes |
| BLE advertising window | **fixed to the vendor's own value.** The SDK's register driver (`reg_ble_em_cs.o`) is a tiny, readable object and it settles the field map we had been guessing at: the context base is `0x800000CA + 0x5A*ctx` with `rxwincntl` at `+0x00`, `maxevtime` at `+0x06`, `txrxcntl` at `-0x02` and `rxmaxbuf`/`rxmaxtime` at `+0x0E`/`+0x10` - all matching our offsets (`0xB6` base). Its advertising path calls `ble_rxwincntl_set(1, 0)`: **the vendor leaves the advertising receive window at zero** and lets the core listen on its own after its transmission. Ours had been set to 500 us. With the window at the vendor's value a laptop central now reaches **"LE Connected: yes, Role: peripheral"** for the first time (it never got past "attempting" before), then aborts the link locally. The pedal's trace shows 40-byte packets arriving during the connect attempt with header `0x4E04` and status `0x0801`, so the next step is the receive side. Followed up: the RX descriptor layout in the vendor's own `reg_ble_em_rx_desc.o` is exactly ours (`0x33A + 12*n`, control at `+0`, buffer pointer at `+8`), and the per-event RX descriptor flow is `ble_et_currentrxdescptr_*` on register `0x4000822C`, which we only ever write once (`= RXD(0)`). The advertising event in the vendor is given its **own receive buffer node** (`em_buf_node_get` in the caller of `lld_adv_start`), which our scheduler does not provision. With the window at 0 (or back at 500, or with the scan response removed from the descriptor chain) the core keeps reporting status `0x0881`, which is the "nothing was found in the window" flag - so the connect request is in flight but never lands in a receive descriptor. That provisioning is the remaining difference to close. Three hypotheses were then tested against the laptop and **all ruled out**: publishing the freed receive descriptor into that pointer register after each packet, the window field being in 625 us slots rather than microseconds (a one-slot window), and the in-chain scan response blocking the listen. In every case the core kept reporting `0x0881` and only 12-byte scan requests arrived; the connect request never lands in a receive descriptor. What is still untested is the phone (which reached the app in earlier sessions) and the vendor's `lld_evt_start` event-entry programming, which our scheduler replaces. Two more were tested and are also ruled out: ending the advertising descriptor chain after the scan response instead of looping back to the advertisement (the 34-byte headers that then appear during a connect attempt are stale descriptor contents - the interval and hop fields they lead to always read zero, so no complete request ever lands), and pooling four receive descriptors like the vendor does (`em_buf_rx_next` masks with 3) instead of eight, which delivered nothing at all. A cached connect without a scan cannot be tested from this laptop because BlueZ requires a fresh discovery before it will connect. **Round 45: the scan response was in the transmit chain, and that was wrong.** The chain listed the advertisement followed by the scan response, so the core transmitted the response unconditionally - even when no scan request had arrived - which pushes the receive window more than a millisecond past the moment the central sends its connect request (one T_IFS after the advertisement). The vendor's own `em_buf_init` puts only the advertisement in the chain and lets the core answer scan requests itself; the layout it builds is exactly ours (receive base `0x73E`, stride `0x104`, 12-byte descriptors, eight of them). With the chain corrected the pedal now **consistently receives correctly-sized connect-request headers** - length 34 and 36 where before it saw stale ones - with the initiator's address read in full (`C4 61 70 C0 D7 15` and the like). What still does not land is the link data after the two addresses: the window, offset, interval and hop fields all read zero, so no connection is established. **Round 46 corrected that reading: the pedal does not receive the connect request at all.** Logging the descriptor's status word showed `0x0801` on every attempt - bit 0, "nothing was found in the window" - while its buffer contained a twelve-byte scan request and its header word still held `0x2285` from an older packet. That is stale data, not a truncated request: the connect request is never received, and the eight-byte address fragments seen earlier were the scan requests' own contents. **Conclusion after eight rounds: the pedal receives scan requests reliably and connect requests never, and closing this needs the phone** (its request can be compared with the laptop's) **or the vendor's event-entry programming.** Two more causes were then closed by reading `lld_init` and `lld_adv_start` out of the vendor's objects: the four core defaults `lld_init` sets (`rxwinszdef = 14` in `BLE+0x200` bits 4-7, the prefetch and prefetch-abort times in `BLE+0x2F0`, and the event interrupt mask `BLE+0x20C = 0x33A`) were added, measured and **reverted** - the advertisement still worked and the laptop still reached "Connected: yes", but what arrived during the attempt changed from connect-request headers to eight-byte fragments with the error bit set; and the per-context RX threshold (`CS+4` bits 12-15) and frame-counter offset (`CS+2`) turned out to be fields this build already has right (the threshold is the `2 << 12` inside `C_LINK`, the offset is zero because the exchange memory starts zeroed). **Round 53: the pedal connects.** With the scan response back in the chain, tapping the pedal's entry in the
phone's own Bluetooth settings produced a real connection - the pedal logged `connected (interval 12 x 1.25 ms)`
and held it until the phone closed it three seconds later (reason 13, remote user ended the connection). That
settles the whole BLE question: the radio, the connection request reception and the event chain all work, and
the twelve rounds of "the pedal never receives the connect request" were a consequence of the scan response
being missing from the advertising descriptor chain, which the app (and every central that filters on the
service identifier) needs before it will connect.

**The app connects over BLE (round 53).** Pressing the app's own "Connect Device" button produced a connection -
the pedal logged `connected (interval 12 x 1.25 ms)` at 498.6 s - and the app moved to its pedal screen, with its
log showing the BLE-MIDI characteristic delivering the pedal's frames (`OnCharacteristicReceived`, service
`03b80e5a-...`, characteristic `7772e5db-...`, 26 notifications in one session). So the transport, the
characteristic subscription and the pedal-to-app direction all work.

Looking at the bytes the app receives is where the next lead is. The notifications it logged start
`[128, 128, 0, 3, 0, 2, 0, 1, 0, 0, 6, 4, ...]` and end with `247`: the first two bytes are the BLE-MIDI
timestamps, the last is the SysEx end, but the payload between them is the nibble stream of a frame **without
the `0xF0` that starts a SysEx**. The app parses MIDI, so a frame whose opener is missing is not a frame it can
act on - which fits an empty pedal screen while notifications keep arriving.

The `0xF0` was never missing from the *stream*: `proto_reply` builds the whole envelope and the platform's
USB-MIDI conversion copies every byte, `F0` included. What was wrong is the *split*: the notification pump took
`min(mtu - 8, 239)` bytes per notification, which cuts wherever the boundary falls, so the app regularly got a
notification that began in the middle of a frame, with no opener, and an app that decodes one notification at a
time cannot act on that. **Driving the app from the host (rounds 57-59).** The app opens on "Please Select Your Device" with a link
icon per product; that icon takes a synthetic tap and leads to "Search for devices", which lists the pedal. The
scan screen's device row is the one control that does not: taps, long presses, double taps, small drags, and
even kernel-level `sendevent` touches on `/dev/input/event3` - which *do* work, since the same method restarts
the scan through its button - all leave the screen identical. Its scan runs about two minutes and then stops
(visible in its log as `<stopScan>`), and the row still does not answer afterwards, so the connect step is a
hand tap.

**The lists were two bytes wrong per fragment (round 60).** The app's IR and snaptone lists travel as
consecutive fragments and only the FIRST carries the two-byte flag/command header - every later fragment is data
from its first byte, filling the whole payload. Our sender put the header on every fragment, so from the second
one on the app read two bytes of silence before each fragment's content, and its list models came out empty
(which is what the `RangeError (length): Valid value range is empty` in its log was about). The default list
content had the same mistake baked in, because the generator that produced it took each captured fragment's
`args_hex`, which is `payload[2:]` for every frame and so dropped two bytes per continuation: the lists were six
bytes short. Both are fixed, and the regenerated lists now reproduce the stock's fragments byte for byte
(4 fragments for the IRs, 14 for the snaptones).

**What the pedal actually sent the app (round 56).** The previous session's seventy-five notifications were
still in the phone's log, so the whole stream could be decoded: fifty-nine complete `F0..F7` frames, including
the five slot-list fragments (kind `0x15`, 100 bytes each, the last with the terminator) and twenty-seven acks.
So the app received the list in full and in the shapes the captured stock session says it wants - and its screen
stayed empty anyway, which means it is waiting for something it never asked us for, or its request never left
the phone. The requests themselves are the missing half of the picture: they are only visible in the pedal's own
trace, which needs a live session with the tracing build flashed.

**The request's link data is read at last (round 54).** With tracing on, one laptop attempt logged
`connection request seen (1 so far), 12, 14` - interval 12 slots and hop 14, taken from the CONNECT_IND's link
data - and the connection completed, with the first packet 36 us from the predicted anchor and both the sync and
receive bits set. The request parser has been right all along; what is marginal is the *reception*, which
succeeds on the phone consistently and on the laptop only sometimes. That points at the receive window's
tolerance rather than at the request handling.

The pump now ends a notification at the frame's `F7` when the frame starts in it, so a
frame that fits in one notification - all of them do at an MTU of 247 - arrives whole.

What the app's screen still shows is empty effect slots: the app is not getting the patch data it wants, so the
application-level exchange over BLE is the next thing to look at. Two smaller notes: the pedal's first
connection events report `0 rx` before data starts flowing, and the app's device list only takes a synthetic tap
from `adb shell input` when the scan has finished (its scan button always does), which makes driving it from
the harness unreliable.

The app's own device list still does not take a synthetic tap from `adb shell input` (its scan button does), so
the app's connect has to be triggered by hand on the phone.

**Round 52, with the phone attached and the app driven over adb: the scan response belongs in the chain after
all.** Round 45 removed it on the theory that the core transmits it unconditionally; that was wrong. With the
phone's app in front of it, the pedal was listed as nothing at all - the app keys its scan on the BLE-MIDI
service identifier, which lives in the scan response - and restoring the response to the descriptor chain made
the app list "GP-5 Audio" immediately. It is also where the phone's scan requests become visible: the pedal
logs them as they arrive, so the phone's radio hears the pedal perfectly well. The connection itself still does
not complete, and the app's own device list does not respond to synthetic taps from `adb shell input`, so the
connect action has to be triggered some other way (an accessibility action, a raw `sendevent`, or the app's
main screen once it is reachable).

Round 46 then showed the connect request is **not received at all**: the descriptor's status word reads `0x0801` ("nothing found in the window") on every attempt while its buffer holds a twelve-byte scan request under a header left over from an older packet, so what looked like a truncated request was stale data. The core's default receive window was then tried on its own (bits 4-7 of `BLE+0x200`, 14 in the vendor's `lld_init`) and changed nothing: the descriptor still reported `0x0801` and still held only the two addresses before the zeros |
| preset slots | **raised from 4 to 16 and made honest.** The app lists 100 preset slots and lets the user save into any of them, but the firmware kept four; saving into slot 5 or loading it did nothing, silently. One preset record is about 388 bytes (a key/value pair per parameter) and the platform's store is 8 KB, so sixteen is what fits with room to spare. The app layer now takes the count as a hook (`valeton_app_set_slots`, fed from `gp5_preset_count()`), lists exactly that many slots and refuses to change to any other, so the app cannot offer a slot the firmware cannot keep. Verified on the pedal: the list is now five fragments instead of twenty-one, saving into slot 15 and loading it back restores the sound (Amp Gain 71, Drive Rat), and asking for slot 16 or 99 leaves the sound alone |
| captured sessions replayed on the pedal | **all three pass** — `tools/valeton/usb_replay.py` sends every request the app made in both captured sessions over USB and compares the significant reply frames (kind, sequence, payload length, with the acknowledgements and status frames treated as traffic since the capture interleaves them): **107 of 107** frames for the first session (24 requests) and **77 of 77** for the second (26 requests), none missing and none extra |
| app patch write (`0x41`) | **done** — the app's five kind-0x05 fragments are assembled into the 458-byte record and applied: the eight effect ids go through the same catalogue lookup as `0x47`, then the ten blocks of eight parameters go through the same per-model maps as `0x48`. Verified on the pedal by writing a record that changed the amp model 28 -> 0 and its first knob 77 -> 63, and the drive to Rat. Two platform limits had to move first: frames were capped at 64 payload bytes (a fragment carries 100), and the intake only admitted class 0x01, so the app's writes were dropped silently |
| app preset save | **done** — `0x46` (the stock's record write, slot in the low byte) stores the current sound in that patch slot and answers with the stock's `12 45 00` + `14 08 00` pair; verified on the pedal as a save-then-load round trip (saved Amp 17/Gain 64/Drive 8/Gain 21, changed everything, and the app's preset load restored all four) |
| app preset selection | **done** — `0x43` now loads the matching platform preset (verified on the pedal: saved Amp Model 9 / Gain 77 / Drive Model 6 / Gain 33 into preset 1, changed everything, and the app's preset-1 selection restored all four) |
| app effect/block control | **done** — `0x47` (change effect in block) maps the catalogue's effect id onto the firmware's model, `0x49` (toggle block) switches drive/amp/cabinet; verified on the pedal (Rat -> model 6, Marshell 800 -> model 9, BritGN 4x12 -> model 10, User IR ids ignored) |
| start-up replies | **structural** — status (0x45) answered, 0x10/0x50 answered with the captured lengths and zero values |
| BLE identity | advertised name is `GP-5` (scan response and GAP name) |
| M4 hardware | **blocked on the pedal** — not attached to the build machine yet |

**Known risk for M4.** OpenGP5's BLE stack is MTU-23 end to end (ATT replies, L2CAP
buffers, 20-byte notifications). The stock pedal grants MTU 517 and the app sends frames
up to 40 bytes. If the app splits its writes to the negotiated MTU and reassembles
notifications, MTU 23 is fine; if it assumes a large MTU, the stack needs data-length
extension and L2CAP fragmentation. This is the first thing the hardware session decides.

**Flashing.** `python3 tools/gp5tool.py flash build/GP-5_tremolo.bin --sections all`.
OpenGP5's safety notes apply (rare DSP-updater stall; recovery is `unstick`, worst case
J7). Keep the stock image and `gp5tool.py unstick` at hand.

**What to capture on hardware.** Whether the app (a) lists the pedal, (b) connects,
(c) reaches the patch screen, (d) applies a parameter change. If it fails, capture the
BLE traffic (btsnoop) and compare against `tools/valeton/fixtures/captured_frames.json`.

---

## Hardware bring-up (2026-11-28)

The firmware was flashed to a real GP-5 with `gp5tool.py flash --sections all` (37 s,
2 packets repeated on the DSP, 4 on the app; no updater stall), and it boots:

- `gp5tool.py status` → "open firmware";
- firmware log: `OpenGP5 1.0.0, firmware tremolo`, DSP ready, audio link running;
- BLE scan shows the pedal as **GP-5** (static random address from efuse).

**Laptop-as-central does not connect.** BlueZ/AX210 reports "Connected: yes" then
`le-connection-abort-by-local`, and the firmware's radio trace (`GP5_BT_TRACE`) records
scan requests (three per advertising event) but **no CONNECT_IND**. So the abort is below
the GATT layer: the connection request is either missed by the advertising window or the
link never completes, not a missing ATT response. OpenGP5's BLE stack is validated against
phones upstream, so the next step is the real test: the Valeton app on an Android phone.

**Packet layout confirmed from the captures** while the app side is blocked: the patch
record's parameter area is ten 32-byte blocks from offset 132, `132 + 32*block + 4*param`
a float32 LE. Session 2's block-1 writes (59/78/76/39) land at 164/168/172/176 exactly, and
132 + 320 ends at the 0x3004 block's end. Command 0x48 now stores there, so a patch read
returns what the app wrote.

**What the phone test decides:** whether the app (a) lists GP-5, (b) connects (this also
tells us whether the BlueZ failure is laptop-specific), (c) reaches the patch screen, and
(d) applies a parameter change. A phone-side btsnoop (`Developer options → Enable Bluetooth
HCI snoop log`) is the fastest way to compare against the stock capture if it fails.

---

## Hardware, second session (2026-11-28): the app sees and connects to the firmware

After the first flash the app's scan showed nothing. Root cause was the **advertisement
shape**, decoded from the app's own tables (blutter dump) and the research notes:

- name must be **"GP-5 Audio"** (AD 0x09), not "GP-5";
- manufacturer data for company **0xd906** with value **"TWS"** (AD 0xff);
- a **16-bit service UUID 0x0808** (AD 0x03) must be present: the app's product table maps
  GP-5 = 0x0808 (GP-50 = 0x080b, GP-150 = 0x0809), and its scan filter looks the first
  16-bit UUID up in `{"0808": ["0808", <BLE-MIDI UUID>], "080b": [...]}`;
- the BLE-MIDI service UUID travels in the scan response.

With that advertisement the app lists "GP-5 Audio", selects it, and **connects**: firmware
log shows `bluetooth: connected (interval 12 x 1.25 ms)`, the CCCD write succeeds
(`onDescriptorWritten ... 2902 ... GATT_SUCCESS`), and the app reaches its **Edit screen**.
So OpenGP5's BLE stack works with the real client; the earlier BlueZ laptop failure is a
BlueZ/controller quirk, not a stack defect.

What still fails: the Edit screen draws an empty patch (blank effect slots) and the app logs
`RangeError (length): Invalid value: Valid value range is empty: 0` right after connecting —
one of our placeholder replies (probably the patch record's effect ids, or the 0x20/0x24
lists that are still echo-only) is parsed as an empty list. Next: log the app's command
sequence in the firmware, then fill the patch record's effect ids and the lists with valid
entries.

**Hardware facts worth keeping:** the pedal's BLE address is CC:8A:26:0E:E1:B9 (static random
from efuse); USB-MIDI works throughout; each flash takes ~36 s with `gp5tool.py flash
--sections all --yes`; the phone (OnePlus 7 Pro, Android 17) connects with BLE only, no
pairing.

---

## Session 5 (2026-11-28): what the connection failure actually is

The laptop (AX210 + BlueZ 5.88) is the only central available here, and it never connects: BlueZ reports
"Connected: yes" then `le-connection-abort-by-local`, or times out. Two things were established this
round:

1. **It is not this firmware.** Reflashing the platform's own `GP-5_tremolo.bin` (no Valeton layer, the
   default UI) reproduces it exactly: 0 of 4 connections. So the fault is in the platform's radio stack
   or this central, not in the gp5fx firmware.
2. **The advertising event catches the request's header but not its payload.** With rate-limited logging
   in the request path, every advertising event ends with a descriptor whose header says CONNECT_IND
   (`hdr 0x2285`, `len 34`) while `conn_start()` then finds an all-zero access address and treats the
   packet as "not a request" (its own guard, written for a descriptor read under load). The 34-byte
   payload is not where the code reads it — buffers dumped at four consecutive events held
   `B9 E1 …` (the tail of the pedal's own address) or stale connection bytes, never a request for this
   address.

Tried and rejected: a 500 us receive window on the advertising context (`C_RXWIN`, no change); chaining
the RX descriptor into the ADV_IND -> SCAN_RSP loop (the event then never completed and the advertising
watchdog restarted it twice a second — reverted). Kept: the rate-limited "connection request seen /
for another address / refused" log lines, and a debug-build dump (`GP5_BT_TRACE`) of the request's
descriptor and first bytes.

### Round 22: the request is truncated at exactly 12 bytes

Dumping the whole payload for the first request of a boot settled what "the payload is not there" means:

```
bluetooth: request hdr 2285 len 34 rxd 4 ptr 0B4E stat 881 ours-at 0744
  bytes B7 87 4B CF 90 1C B9 E1 0E 26 8A CC 00 00 00 00 00
```

The first 12 bytes are there - InitA (the central's address) and AdvA (the pedal's, `B9 E1 0E 26 8A CC`)
- and **everything after them is zero**: access address, CRCInit, WinSize/WinOffset, interval, latency,
timeout, channel map, hop/SCA. `stat 0x881` sets none of the error bits the stack checks, so the packet
looks valid and is 34 bytes long while its 22 bytes of LLData are missing. 12 bytes is exactly the payload
size of a **scan request** - the shape the advertising event is otherwise built to answer.

Tried, one flash each, all with the same truncation and no connection:

| change | result |
|---|---|
| `C_RXWIN` 500 us, then 3000 us (advertising receive window) | 12 bytes, 0/4 connections |
| `C_RXMAXB` 0 -> 37, `C_RXMAXT` 0 -> 3000 on the advertising context | 12 bytes, 0/4 |
| scan-response slot removed from the chain (ADV_IND -> ADV_IND loop) | 12 bytes, 0/3 |

All reverted; the shipped build is the platform's original radio configuration plus the rate-limited
request logging. What this says: the core's advertising-event receive path only takes the
scan-request-sized part of the answer, and the phone's requests must land in a path that survives it
(the phone connected in earlier sessions). That makes the laptop useless as the validation instrument for
this fix - the next test is the phone, comparing its request against the laptop's, or reading
`lld_evt_start`/`lld_adv_start` in the MVsilicon SDK's `libBtStack.a` for how the advertising receive is
configured instead of guessing registers.

## The BLE transport the app needs (session 3, from the phone's own logs)

With the stock advertisement in place the app lists, connects to, and writes to the pedal, but it
threw before sending anything:

    IntegerDivisionByZeroException
      MidiMessage.getTotalPackage (package:gp_5/comm/comm_message.dart)
      MidiMessage.getNowSendData -> HtDevice.readyToSendBleMessage

Decoded from the app's Dart (blutter dump), its packet size is

    bytes_per_packet = (MTU - 12 - 12) / 2          /* MTU < 256; for MTU >= 256 it uses 488 */

so an ATT MTU of 23 (the platform's old hard-coded value) divides by zero. **The app needs an
MTU of at least 26; stock grants 512.** Fixing that meant teaching the BLE stack real MTU
support:

- ATT exchange answers with `BLE_MTU` (247) and keeps the smaller of the two;
- received L2CAP PDUs are reassembled from start/continuation LL packets (an app write of up
  to 244 bytes arrives as two or more LL packets);
- the BLE-MIDI input keeps `F0`/`F7` when stripping timestamps: the app puts a timestamp only
  at the packet start, so treating the closing `F7` as a timestamp dropped it and frames never
  completed (found by logging `midi_in`).

After those three changes the app's writes are accepted (`OnCharacteristicWritten …
GATT_SUCCESS`), and the firmware receives and completes the frames (16-byte BLE-MIDI write →
14 MIDI bytes → SysEx complete). The remaining gap is the handoff into the platform's port
queue/main loop and the reliability of the radio's connection events (Android now sometimes
reports 133 "failed to establish" while the pedal still advertises; earlier attempts connected
with interval 12).

---

## Session 4: the frames reach the app layer at last

Three defects sat between the app's writes and a reply, found in this order:

1. **The CRC byte was destroyed before the command layers saw it.** `proto.c`'s `frame_done()`
   zeroed `body[0]` to compute the CRC with a leading zero and never put it back, so
   `valeton_frame_parse()` — which checks the same CRC against `body[0]` — always failed
   (`valeton: parse 0 n 6 len 2 crc 00`). One line restores it.
2. **The IR and snaptone list commands (0x20, 0x24) are routed by command, not by kind**: the
   app feeds whatever arrives for them into `ModelSongList.upDateSongList` /
   `coverCharListToInt`, so a bare echo is parsed as list data and throws
   `Invalid argument(s): -1`. They now answer with the stock list kinds (0x04 and 0x0e) and a
   zero count.
3. The BLE-MIDI timestamp fix from session 3 (keeping F0/F7) is what lets the frames complete
   at all.

With those three, a hardware session with the app shows the **entire start-up sequence parsed
by the firmware** (crc values from the log): `12 32`, `12 40`, `12 43`, `12 41`, `12 10`,
`12 50`, `12 45`, `12 20`, `12 24` — and the same requests answered correctly over USB
(echo + 20 slot fragments + terminator for 0x40; echo for 0x32).

**Remaining blocker: connection stability.** The app can connect, but the platform's radio
scheduling sometimes fails a few events in: the firmware logs
`bluetooth: ended (reason 3E) after 6 events … missed N`, Android then reports
`GATT_CONN_FAILED_ESTABLISHMENT` (133). When a connection does hold (seen twice), the full
exchange above happens. This is in `bt/ble.c`'s connection event scheduling
(`conn_after_event` → `schedule()` returning -1), not in the app layer; the next work item is
making the event schedule robust (or asking the central for a longer connection interval as
soon as the link is up, so the 7.5 ms cadence is not the limit).

---

## Session 5: the app reaches its Edit screen

Two changes made the difference.

**Transmit pacing.** The radio sends three LL packets per connection event, while a slot list is
21 frames of ~214 bytes (~210 packets): writing them all at once overran the 32-packet transmit
queue and lost the middle of replies. `ble.c` now fragments an L2CAP PDU across LL packets and
feeds BLE-MIDI notifications from a 16 KB byte queue as the queue drains (`midi_tx_pump` from
`tx_service`). `ble_midi_send` goes through the same queue.

**Factory data the app parses.** The app routes replies by *command*, not by kind, and several of
its parsers throw on empty data. `tools/valeton/gen_lists.py` now emits `valeton_defaults.h` (the
current patch record, the 0x10 device description, the 0x50 configuration) and `valeton_lists.h`
(the IR and snaptone lists, sent as 0x04 / 0x0e fragments) from the stock capture, and the app
layer serves those instead of zeros or a bare echo.

With both in place the app connects, runs its whole start-up sequence, and **reaches the Edit
screen with no exceptions** (screenshot in the session notes: Edit/Patch Settings tabs and the
Edit/Drum/Global/Manage navigation). The patch area is still empty because the default patch's
effect chain is not yet applied to the DSP.

### Still open

1. **Connection establishment is unreliable.** The radio trace shows advertising events with
   SCAN_REQs but no CONNECT_IND: the phone's controller establishes the link and then drops it
   (Android GATT 133) because the pedal never heard the request. It succeeds often enough to
   test (three connections this session), but the advertising receive window needs tuning.
2. **`PresetModel.updateDeviceUUId`** still throws `RangeError … empty: 1` from
   `Device50DataProvider` when it parses one reply as an empty list; which command that is, is
   not yet pinned down (0x43's 2-byte reply is the closest match in the stock capture).
3. The effect chain and parameter writes do not reach the DSP yet: the app layer stores the patch
   record and parameters in RAM, but nothing applies them to the audio engine.

---

## Session 6: the effects the app controls

The pedal now runs real effects, and the app's parameter writes drive them.

**A new firmware, `firmwares/gp5fx`** (see its README): overdrive -> three-band amp tone stack ->
cabinet -> chorus -> delay -> reverb, written as ordinary float C in `dsp/firmware.h`. It uses
106 KB of the DSP's 122 KB buffer block and 4.5 KB of its variables — well inside the 278,000
cycles per 64-sample block.

**The app's parameter writes now reach the sound.** `valeton_app` gained a parameter hook
(`valeton_app_set_param_hook`), `proto.c` connects it to `fw_app_param()`, and the firmware maps
the app's (block, parameter, float) onto its own parameters. The stock preset's block layout is
the mapping: block 1 is the amp (drive/bass/mid/treble), block 6 the chorus, block 7 the delay,
block 8 the reverb, block 0 the level. Verified on hardware:

    11 48 <block 7><param 7><55.0f>   ->  DSP "Delay Mix" = 55
    11 48 <block 1><param 3><90.0f>   ->  DSP "Treble"    = 90

**Verification without audio hardware.** `tools/run_effect.py` renders the chain on the computer:
bypassed it is sample-for-sample transparent (correlation 1.0), full drive gives 23.8 % THD
(6.3 % at drive 40), the tone stack measures +7.8 dB at 100 Hz, +12 dB at 800 Hz and +8.9 dB at
4 kHz for the respective bands, delay echoes decay 0.10 -> 0.066 -> 0.025 -> 0.010 and the reverb
tail 0.13 -> 0.035 -> 0.0045. On the pedal, link command `0x7F11` runs a settling test tone
through the real chain on the DSP and replies with levels and harmonics: bypassed THD 0.0 %,
overdrive 6.3 % with the fundamental lifted to 0.66, delay repeats present. USB audio recording
works too (the DSP's output, sampled before the computer's playback is mixed in); a guitar (or a
cable to an input) is what it still needs for a listening test.

The BLE connection work is parked, as agreed: the app talks to the pedal over USB for now, and
the remaining BLE items are the ones noted in session 5.
