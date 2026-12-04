# Hardware bring-up: path to a real FM-1

The single source of truth for getting Crescent from "host/web simulator only" to "flashed and
running on a real FM-1." Work has been repeatedly interrupted by API rate limits across several
agents/sessions — **read this file first, before touching anything else, to see what's actually
done versus assumed.** Update it as you go: check off what you finish, add notes where you hit
something worth knowing, and leave the next unchecked step clearly actionable for whoever (or
whatever agent) picks this up next.

**Status at a glance:** Phase 0, Phase 1 and Phase 2 done. **A real device build links and
produces a flashable `.fwsc` package** (`crescent/build/crescent.fwsc`) for the first time --
confirmed by actually running the build, not estimated. Phase 4 (packaging) effectively fell out
of that for free. What's left: Phase 3 (CPU/real-time budget) and Phase 5 (hardware verification)
both genuinely need the user's physical FM-1 connected over USB -- no agent can do either
remotely. See Phase 2 below for the full trim history and memory breakdown, and Phase 4 for the
exact flash command.

---

## Phase 0 — Environment prerequisites

- [x] **Podman installed and running.** `podman machine init` + `podman machine start` done.
      A `docker` shim (`/opt/homebrew/bin/docker` → `podman`) is in place so `tools/build.py`'s
      existing hardcoded `docker`-named subprocess calls work without any script changes.
- [x] **JieLi toolchain fetched**, via `tools/get_toolchain.sh`. Lives at
      `~/.jieli/toolchain` (`JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"`). Confirmed it
      contains a real `pi32v2/bin/clang++`, not just `clang`.
- [x] **AC79 SDK cloned**: `~/fw-AC79_AIoT_SDK`
      (`git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13`). Confirmed all three files
      `tools/build.py` needs are present: `cpu/wl82/tools/uboot.boot`, `cpu/wl82/tools/cfg_tool.bin`,
      `cpu/wl82/tools/cfg/eq_cfg_hw.bin`.

Nothing else to do here unless a fresh machine/session needs this redone from scratch.

---

## Phase 1 — Build-system C++ support for the real device target

**Done.** `tools/build.py` now compiles and links the app's real C++ (`fm1.toml` `cxx = [...]`,
14 files: `plaits_wrap.cc` + 6 Plaits engines + physical-modelling + `resources.cc` + 3 stmlib
units) against the real JieLi `pi32v2/bin/clang++`, through a new `cxx_dev_objects()` (next to
`cxx_objects()` in `tools/build.py`) and a `"cxx"` sentinel in `tc()` alongside the existing `"cc"`
one. Verified with a real, full device build of the `crescent` app: every C++ unit compiles, and
the link reaches a real `.elf` layout (Phase 2 below covers the one thing it currently fails on,
which is a RAM budget question, not a toolchain one).

- [x] Extended `tools/build.py`'s firmware-build function (`build_app`) with a C++ compile step:
      `cxx_dev_objects()` builds the units, `build_app` folds them into its own `units`/`objs` and
      adds the two libraries they need to the final `ld` call.
- [x] **KARMA's plan (hand-written shim headers for `algorithm`/`cmath`/`cstdio`/`cstdlib`/
      `cstring`) turned out to be unnecessary.** The AC79 SDK bundled with the toolchain
      (`~/fw-AC79_AIoT_SDK`) ships a complete, real LLVM libc++ at `include_lib/c++` — full STL
      headers plus prebuilt `libc++.a`/`libc++abi.a`/`libemutls.a` — and a complete real newlib at
      `include_lib/newlib` — headers plus `libc.a`/`libm.a`/`libcompiler_rt.a`. Pointing the real
      compiler at the real headers, rather than hand-rolling minimal stand-ins, is what actually
      got discovered by attempting the compile (per the instruction below) rather than assumed.
      `cxx_sdk_dir()` copies just `include_lib/c++/include` + `include_lib/newlib/include` + the
      two libraries actually needed (see below) into `build/cxx_sdk/`, same reason `radio_units()`
      already copies its own BLE/WiFi SDK subset into `build/ble/sdk` rather than mounting the SDK
      into the long-lived build container directly.
- [x] Got a full device build of the `crescent` app to compile *and* link, modulo the Phase 2 RAM
      question below (a real `.elf` layout is reached; the link only fails on a region overflow,
      not a missing symbol or a compiler error).
- [x] **The real STL/libc surface this needed, recorded for the next engine or app that hits it:**
  - **Compiles clean once pointed at the SDK's real headers for 13 of the 14 files.** No shim
    content needed at all for `<cmath>`, `<algorithm>`, `<cstring>`, etc. themselves.
  - **Two command-line `-D` flags**, not header changes, fix the rest (must be command-line, not
    `#define`d in a header this app controls: `<chrono>`, pulled in before any of this app's own
    headers get a turn, pulls these newlib headers in first, and their include guards make a
    later #define-then-reinclude of the same macro a no-op):
    - `-D_POSIX_TIMERS=1 -D_POSIX_THREADS=1 -D_UNIX98_THREAD_MUTEX_ATTRIBUTES=1`: newlib gates
      `sched_yield()`/`nanosleep()` (which libc++'s `<atomic>` — pulled in transitively by
      `<algorithm>`'s `<memory>`, needed for `std::min`/`max`/`sort` even though nothing here uses
      `shared_ptr`'s refcounting — calls directly for its pthread-backed mutex/condvar path) and
      `PTHREAD_MUTEX_RECURSIVE` behind these, undefined by default outside `__rtems__`.
    - `-D_XOPEN_SOURCE=600`: `math.h`'s `M_PI` etc. are gated behind `_XOPEN_SOURCE>=500` or
      `!__STRICT_ANSI__`; `-std=c++11` (not `gnu++11`) sets the latter.
  - **One real shim remains**, `device/cxx_shim/pthread.h`: libc++'s own `__config` bakes in
    `_LIBCPP_HAS_THREAD_API_PTHREAD` unconditionally (an `#ifndef`-free `#define`, not overridable
    from the command line), and the SDK's own `pthread.h` (`include_lib/c++/simple_pthread/`) is a
    real FreeRTOS-backed implementation — a dependency this single-threaded, no-RTOS app has no
    reason to take on. The shim supplies trivial, single-thread-correct bodies (lock/unlock always
    succeed, `pthread_once` runs its init exactly once via a flag, etc.) for exactly the surface
    `<atomic>`'s header needs to type-check, reusing newlib's own
    `pthread_mutex_t`/`pthread_cond_t`/`pthread_once_t`/`pthread_t`/`pthread_key_t`/
    `pthread_mutexattr_t` types rather than redeclaring them (also gated behind `_POSIX_THREADS`).
    None of it is ever actually called or linked in: confirmed by linking the object files alone
    and finding zero references to any `pthread_*` symbol in the result.
  - **Link-time: only `libcompiler_rt.a` + `libc.a` needed, not `libc++.a`/`libc++abi.a` at all.**
    `-fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit` (same flags
    `build_host` already used) turned out to drop every actual link-time need for the C++ runtime
    too. Confirmed by linking the 14 object files alone against only those two libraries: zero
    undefined symbols remained. The only things actually pulled from the SDK's libraries are
    soft-float compiler-rt helpers (`__addsf3`, `__mulsf3`, etc. — this target has no hardware
    float) and `memset`.
  - **The app's own plain-C side hit a related but separate gap**, found by the same real build:
    `crescent/app.c`'s `#include <string.h>` (for `strcat`/`strcpy` in a few screen-label
    helpers) has never worked on a real device build either — `felucca-bsp`'s `bsp/chip/libc.c` is
    deliberately freestanding (providing only `memset`/`memcpy`/`memcmp`, the few symbols the
    compiler itself may call implicitly) and its signatures (`unsigned n`) conflict with newlib's
    (`size_t n`) if newlib's `string.h` is exposed to it. Fixed by *not* reaching for newlib here:
    `app.c` now has its own tiny `str_append`/`str_set` (named apart from the standard functions on
    purpose, so there's no shadowing risk on host/web either) for its few bounded, known-short
    label suffixes, and dropped both `#include <string.h>` and an unused `#include <stdio.h>`.

---

## Phase 2 — RAM budget

**In progress — the gap is down to 168,244 bytes (~164.3 KiB), confirmed by a real link.** The
Phase-1 build reaches a real link and the linker reports the *exact* overflow, not an estimate.

fm1-base's default (`ram_layout` unset / `"fixed"`) split: `RAM` (`.data`/`.bss`) 96 KiB,
`POOL` (big buffers, `PLAT_POOL`) 336 KiB. The app's own big static buffers were plain `static`
(landing in the 96 KiB `RAM` region) rather than tagged `PLAT_POOL`; fixed first (`crescent/app.c`:
`voices`, `fx`, `sel_prev_plaits` all gained `PLAT_POOL`, a no-op on the host, so this cost nothing
on host/web and is correct regardless of what happens below). That alone fixed the `RAM` region
(no longer overflowing) and moved the whole problem into `POOL`.

**First two trims applied and confirmed** (the user's call, not a mechanical default): `FX_DELAY`
dropped entirely (its 1.0 s stereo buffer was the single largest item, 344.5 KiB), and the two
`reverb_plate_t` instances (`fx->reverb` for `FX_REVERB`, `fx->send_reverb` for K4's always-on
send) merged into one shared instance — `fx_process` now skips the separate send pass when
`FX_REVERB` is already running and folds K4 into that one pass's decay instead, since the two were
never actually needed simultaneously (`crescent/fx.c`'s `fx_reverb`/`fx_reverb_send`,
`crescent/state.h`'s `fx_state_t`). Saved 344.5 + ~54 = ~398.5 KiB. Before: overflow 576,420 bytes.
After (relinked and confirmed): **overflow 168,244 bytes.** FX_DELAY can come back once there's
RAM to spare, as a `cxx`-independent, purely-mechanical re-add.

What's left in `POOL`:

| Buffer | Real size | Where |
| --- | --- | --- |
| `grain_buf[44100]` | 172.3 KiB (1.0 s mono) | `crescent/state.h` `fx_state_t`, `FX_GRAIN_BUF_LEN` |
| `reverb` (1 × `reverb_plate_t`, shared) | ~54 KiB | `crescent/state.h` `fx_state_t`; `lib/reverb_plate.h` |
| `voices[POLY]` Plaits arenas | 129 KiB (4 × `PLAITS_VOICE_BYTES`) | `crescent/app.c`; `lib/plaits_voice.h` |
| `sel_prev_plaits` (SEL-screen preview) | 32 KiB (1 × `PLAITS_VOICE_BYTES`) | `crescent/app.c` |

**Tried `ram_layout = "packed"` directly (`crescent/fm1.toml`) and relinked: helps a lot, doesn't
close it alone.** One 464 KiB `SRAM` budget instead of the 96 + 336 KiB split took the overflow
from 168,244 down to 73,076 bytes (~71.4 KiB) -- real numbers from a real link, not the "should
comfortably close it" guess an earlier version of this doc made before actually trying it. Kept
(`ram_layout = "packed"` is in `fm1.toml` now; it's a no-op on host/web, confirmed) since it's a
straightforward win either way.

**Then, the user's call: reused the SEL preview buffer and dropped `POLY` 4 -> 3.** Both applied
and confirmed by relinking:
- `sel_prev_plaits`'s dedicated 32 KiB union is gone; `sel_render_preview()` (`crescent/app.c`) now
  borrows `voices[POLY - 1]`'s own Plaits arena instead, but only when that voice is actually idle.
  Claimed and released under `plat_lock`/`plat_unlock`: while claimed, the voice's `note` is set to
  a non-`NOTE_NONE` sentinel (keeps `voice_note_on_bend`'s free-slot search off it) *and* its `age`
  is set to `0xFFFFFFFF` (keeps its oldest-steals-first fallback off it too -- that path ignores
  `note` entirely and would otherwise still grab an idle-looking slot mid-render). If the voice
  turns out to be busy, the preview call just leaves the on-screen waveform showing its last
  contents rather than interrupting a real note for a screen update.
- `POLY` 4 -> 3 (`crescent/state.h`; `RT_MAX_ACTIVE` now reads `POLY` directly instead of its own
  hardcoded `4`, so it can't drift out of sync again).

Result: overflow 73,076 -> **7,184 bytes (~7.0 KiB)**. Extremely close.

**Full memory breakdown, corrected** (the first version of this table conflated flash with RAM --
see the logo entry in the checklist above for how that was caught): pulled directly from the
compiled object files via the real toolchain's `nm --print-size --size-sort`, split by the actual
linker-script region each symbol's type lands in (`b`/`d` = RAM `.bss`/`.data`; `r`/`R` = flash
`.rodata`, `device/app_packed.ld`'s `.text` -> `XIP`, never counts against the SRAM budget):

**Real RAM** (~482 KiB total measured across every symbol, not just the top ones -- matches the
packed SRAM budget almost exactly):

| Size | Symbol | What |
| --- | --- | --- |
| 231,904 B (226.5 KiB) | `fx` | `fx_state_t`: `grain_buf` (now 158,760 B at 0.9 s) + the shared `reverb_plate_t` (~55 KiB) + the grain pool and small state |
| 115,200 B (112.5 KiB) | `cv_px` | The screen framebuffer: 240x240 RGB565. Platform-owned (`device/gfx.c`) -- the real target if more RAM is ever needed badly enough to justify an indexed-palette framebuffer + blit-time expansion (a much bigger, riskier change than anything else in this doc; not attempted) |
| 99,324 B (97.0 KiB) | `voices` | `voice_t[POLY]`, POLY=3: each voice's 32 KiB Plaits arena plus its oscillators/filter/envelope/block cache |
| 8,192 B | `uo_ring` | Platform USB-out ring buffer (felucca-bsp) |
| 4,096 B | `abuf` | Platform audio buffer |
| 3,840 B | `st_buf` | Platform buffer |
| 2,396 B | `arp` | This app's `arp_t`: Raintree's tree data, arp/Turing state |
| 2,048 B | `ua_ring` | Platform USB-audio ring buffer |
| rest | — | Small platform buffers and this app's own small state (`seq`, `patch`), each well under 1 KiB |

**Flash (`.rodata`/XIP) -- does not affect the SRAM overflow this phase was chasing at all:**
Plaits' `wav_integrated_waves` (49.5 KiB), all five Barlow font sizes (~56 KiB total), the boot
logo (2,592 B now, was 41,472 B as RGB565), Plaits' DX7 SysEx banks and its sine/wavefold/
pitch-ratio/atan lookup tables (~20 KiB total). Flash has its own `XIP` budget (`LENGTH = 0x9DFBC`,
~630 KiB) but nothing here came close to it.

- [x] Got the actual `.bss`/`.pool` usage from a real link (not estimated).
- [x] Dropped `FX_DELAY` and merged the two `reverb_plate_t` instances into one (user's decision,
      confirmed by relinking): overflow 576,420 -> 168,244 bytes.
- [x] Switched `ram_layout = "packed"` in `crescent/fm1.toml` (confirmed a no-op on host/web,
      confirmed by relinking on device): overflow 168,244 -> 73,076 bytes.
- [x] Reused the SEL preview's arena and dropped `POLY` 4 -> 3 (user's decision, confirmed by
      relinking): overflow 73,076 -> **7,184 bytes**.
- [x] **Tried converting the boot logo to a packed 1-bit bitmap (16x smaller, 41,472 -> 2,592
      bytes) on the theory that it was eating into the same budget -- confirmed by relinking that
      it wasn't.** `crescent_logo`/`crescent_logo_bits` is `static const`, which this platform's
      linker script places in `.rodata` -> flash (XIP), not SRAM (confirmed with the real
      toolchain's `nm`: type `r`/`R`, not `b`/`d`). Overflow stayed at exactly 7,184 bytes. Kept
      the smaller logo anyway (real flash-size win, just not a RAM one) and corrected the memory
      table above, which had conflated flash (rodata: fonts, Plaits' LUTs/wavetables/SysEx banks,
      the logo) with real RAM (bss/data: `fx`, `cv_px`, `voices`, and the small platform buffers)
      -- only ~482 KiB total is real RAM, matching the packed SRAM budget almost exactly; the rest
      of what looked alarming in that table never mattered to Phase 2 at all.
- [x] **Trimmed `FX_GRAIN_BUF_LEN`** (`crescent/state.h`) from 44100 to 39690 samples (1.0 s ->
      0.9 s, ~17.6 KiB) -- user's decision, confirmed by relinking: overflow 7,184 -> **fits**,
      with 10,456 bytes of SRAM free (`.data+.bss` 30,784 B + `.pool` 428,792 B = 464,680 B of
      475,136 B available; 8,192 of the free bytes are the build's own mandatory kept-spare).
- [x] **A real device build now links and produces a flashable package (re-verified with all 24
      Plaits v1.2 engine slots).** `tools/build.py crescent` (no `--host`/`--web`) completes in
      full: `crescent/build/crescent.bin` (309,216 B with all 24 Plaits engines; was 216,472 B with
      6), `crescent/build/loader/ota.bin` (12,943 B), and the installable
      `crescent/build/crescent.fwsc` (616,099 B, identity `FM-1_9000`). SRAM stayed byte-for-byte
      identical at 464,680 B of 475,136 B (10,456 B free). Adding the extra 18 Plaits slots
      (40 `cxx` files total) hit three small link gaps on `pi32v2`, all fixed: `NoiseEngine` needed
      single-precision `sqrtf` (linked SDK `libm.a` in `tools/build.py`), `ChordBank` needed
      `std::sort<float*>` (`-D_LIBCPP_DISABLE_EXTERN_TEMPLATE` in `tools/build.py`), and
      `SixOpEngine`'s `std::copy` called `memmove` (SDK `libc.a` bundles `memcpy`+`memmove` in one
      `lib_a-memcpy.o`, colliding with `bsp/chip/libc.c`'s `memcpy`; resolved with a freestanding
      `#ifndef PLAT_HOST` `memmove` in `crescent/plaits_wrap.cc`). All safety checks passed
      (`.ram_text` 1580 insns, no inlined 64-bit multiply, no soft-double routines, register-access
      scope). Phase 4's packaging step is done as a direct result -- see Phase 4 below.

---

## Phase 3 — CPU / real-time budget

**Not started, and currently unmeasurable** — no real hardware has been involved in this project
at any point, so there's no reference for the chip's actual real-time audio budget (clock speed,
per-block deadline). The host simulator's "0.2-0.5% of real time" figures are desktop-CPU numbers
and tell us nothing about the embedded target.

- [ ] Once there's a real device build (Phase 1) and it fits in RAM (Phase 2), the only honest way
      to check this is on actual hardware: flash a build, watch for audio dropouts/xruns
      (`plat.h`'s stats — `plat_cpu_pct`, `plat_xruns` — are exactly for this) under worst-case
      load (3 voices, a CPU-heavy Plaits engine like String or Grain, Raintree running, a granular
      FX active).
- [ ] If it's too hot: KARMA's own build profiles individual engines and selectively promotes the
      expensive ones to `-O2` (see `CXX_FAST` in its `tools/build.py`) rather than optimizing
      everything uniformly — a reasonable model to follow here too if needed.
- [ ] Record actual measured numbers here once they exist. Until then, don't trust any CPU
      assumption carried over from host-sim testing.

---

## Phase 4 — Package and flash safety

**Package produced.** `tools/build.py crescent` (with `JIELI_TOOLCHAIN`/`AC79_SDK` set, no
`--host`/`--web`) builds the package as a normal side effect of a successful link -- no separate
`--package` step was needed. Current artifacts (all 24 Plaits v1.2 engine slots):
- `crescent/build/crescent.bin` (309,216 B) — the app image
- `crescent/build/loader/ota.bin` (12,943 B) — the update loader, built fresh each time, same as
  every other fm1-base firmware; nothing here touches it
- `crescent/build/crescent.fwsc` (616,099 B, identity `FM-1_9000`) — **the installable package**

- [x] Produce a real `.fwsc` package: done, see above.
- [ ] Sanity-check the update loader / rescue path is untouched (app-level changes shouldn't
      affect it, and the loader rebuilds from felucca-bsp's own unchanged source, but this hasn't
      been verified *on real hardware* — only that it builds). The rescue mechanism (hold
      **OCT-** at power-on for update-only mode; automatic fallback there after two boot crashes)
      is the actual safety net for the first real flash attempt.
- [x] **The flash command**, once the user has a real FM-1 connected over USB:
      ```sh
      python3 tools/fm1_install.py crescent/build/crescent.fwsc
      ```
      `--info` alone (no package argument) reports the identity of whatever FM-1 is connected,
      useful to confirm the connection works before attempting the real install. See
      `tools/fm1_install.py --help` for `--classic`/`--force`/`--yes` and what they change — the
      plain invocation above is the one to use first.

---

## Phase 5 — Real hardware verification

**In progress (2026-11-25).** The user flashed the package; it boots and runs (identity `FM-1_9000`). macOS may
list the MIDI port under an older firmware's cached name ("Mutable Dreams FM-1"): `fm1_install.py --info` is the
check of what really runs.

Found on hardware, not on host/web:

- **Plaits sounded detuned and aliased: the C++ was soft-float.** `cxx_dev_objects` compiled the app's C++ without
  the FPU flags the C gets (`-mcpu=r3 -mfprev1`), so every Plaits float op was an `__mulsf3`/`__addsf3` call; renders
  overran their half and the DMA replayed stale audio. Fixed: the C++ gets `*FPU` and `-O2`, and the build now fails
  if any soft-single routine is linked. Installed; not yet confirmed by ear.
- **The plate reverb sounded bad**: replaced by Mutable Instruments Clouds' own reverb (`lib/clouds_reverb.h`), with
  Clouds' one-knob mapping on K4; 22 KiB of SRAM back (32,856 B free).
- **USB-MIDI debugging, for the next agent:** `.venv/bin/python tools/fm1_remote.py log` works on this build, but its
  `late` is TIMER5's late ticks, not late audio halves; `crashes`/`stats` need `crash_history = true` /
  `debug_stats = true` in `fm1.toml` (off), and `screen` needs the app to feed the screen reader (it doesn't).
  The FM-1's output can be recorded over USB audio (`ffmpeg -f avfoundation -i ":CRESCENT FM-1"`): it is taken
  after MASTER, so MASTER must be up.
- **Analog clock, looked into and parked (2026-11-26):**
  - *Out of the TRS jack: not possible.* The FM-1's jack is a Type-A TRS MIDI **in** (M-VAVE's specs, reviews;
    ChoralRoot's manual: "the TRS jack is a MIDI input"); felucca-bsp maps PH8 to UART1 RX only and the platform
    has no TRS out (`TO_USB`/`TO_BLE` only). Behind a usual MIDI-in optocoupler the chip cannot drive the jack. No
    FM-1 firmware found sending anything out of it (ChoralRoot's clock out is USB/Bluetooth).
  - *Clock out instead:* USB MIDI clock (24 ppqn + start/stop, a GLO option), and/or a Pocket-Operator-style sync
    pulse on one channel of the audio out (that channel lost to the synth while on). Not built; the user's call.
  - *Analog clock IN through the TRS jack: maybe.* A pulse lighting the input's optocoupler LED would read as a long
    low on PH8 (a UART break), countable from TIMER5's 10 kHz tick or the UART. Caveats: Type-A wants current ring
    -> tip, so a plain mono (TS) sync cable (tip hot, ring grounded) drives it backwards and a ring-hot adapter is
    needed; PO pulses (a few volts, short) may be too weak, a 5 V Volca/modular clock likelier. Next step if
    resumed: a debug build counting PH8 low pulses / UART breaks in `fm1_remote.py log`, then try a real source.
  - *Tried (2026-11-27):* the firmware now counts PH8's falling edges at 10 kHz and shows them with the UART's bytes on
    GLO CLOCK (GLO CLOCK SYNC follows them: app.c sync_poll, device/midi_uart.c trs_clock_sample). A working analog
    clock (it clocks another synth over a mono cable) on a plain mono cable: **0 pulses, 0 UART bytes**: the
    optocoupler never lights, as expected with the pulse on the tip and the ring grounded (Type A wants ring -> tip).
    Next: a Type A <-> Type B MIDI adapter (it swaps tip and ring: the pulse on the ring, ground on the tip) or a
    ring-hot cable, then try again.
  - *Works (2026-11-27)* from a Bastl Kastle 2: its patch bay's + (logic high, ~5 V through a resistor) patched to
    SYNC OUT R (the SYNC OUT jack's ring), a stereo TRS cable to the FM-1. The ring sits high, the tip carries the
    clock: the optocoupler lights between pulses, the line goes low at each pulse's end. GLO CLOCK SYNC follows the
    tempo. The edge counted is the pulse's end (a few ms late): count the line's rising edge instead before locking
    the steps to the pulses. A plain mono cable can never work (the pulse on the tip, the ring grounded).
  - *Clock OUT of the jack: impossible, whatever the cable.* The jack's contacts reach only the optocoupler's LED
    (and its resistor and diode); the chip sees the other, isolated side (PH8). Nothing the firmware does puts a
    voltage on tip or ring. Clock out would have to be USB MIDI clock or a pulse on one channel of the audio out.
  - *Also works:* a MIDI DIN cable with a Type B adapter at the Kastle and a Type A one at the FM-1 (they swap tip and
    ring), with − patched to SYNC OUT R (the FM-1's tip held low). The pulse's start is seen. See `docs/ANALOG_CLOCK.md`.

- **All 4 Cloudy modes + homage renames (`Cloudy`, `Beady`, `Plaity`, `Marbly`) built for real hardware (2026-12-03):**
  - Renamed Mutable Instruments-inspired features thoroughly across UI and docs to **Plaity** (24 SEL engines,
    labeled `PLAITY` on SEL), **Marbly** (`ARP` and `LFO`), **Beady** (`FX`), and **Cloudy** (`CLOUDY GRANULAR`,
    `CLOUDY STRETCH`, `CLOUDY LOOPING DELAY`, `CLOUDY SPECTRAL`, plus the shared Cloudy reverb).
  - Ported Stretch (`CloudyWSOLAPlayer` + vendored `clouds::Correlator`), Looping Delay (`clouds::LoopingSamplePlayer`
    + `clouds::PitchShifter`), and Spectral (`stmlib::ShyFFT` + `clouds::FrameTransformation`, 2× decimated to
    22.05 kHz at 2048-pt FFT, pipelined 1 stage per 256-sample Core-2 audio block so peak work stays ~1 ms) in
    `crescent/cloudy_wrap.cc` / `lib/cloudy_fx.h`, aliasing `fx->grain_buf` (~155 KiB).
  - Added `OCT-` + `OCT+` chord Freeze toggle (suppressing octave changes) and `ALGORITHM` Pitch (-24..+24 st) across
    all 4 Cloudy modes and Beady — zero shift button needed.
  - Real FM-1 device build verified: `crescent.bin` 479,888 B, SRAM 466,732 B of 475,136 B (+16 B over prior build;
    8,404 B free, 8,192 B kept spare), zero soft-double/soft-single routines, all safety checks pass.

Still to check:

- [ ] User flashes it (with the exact command Phase 4 documented).
- [ ] Confirm boot, confirm audio across Plaity engines and all 4 Cloudy modes (including Cloudy Spectral CPU load
      on Core 2, and `OCT-`+`OCT+` Freeze), confirm no crashes/xruns under worst-case load, confirm all screens render.
- [ ] Record what actually happened here, including anything that worked on host/web but not on
      hardware — that's exactly the kind of gap this whole document exists to catch early next
      time.
