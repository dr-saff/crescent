# Hardware bring-up: path to a real FM-1

The single source of truth for getting Crescent from "host/web simulator only" to "flashed and
running on a real FM-1." Work has been repeatedly interrupted by API rate limits across several
agents/sessions — **read this file first, before touching anything else, to see what's actually
done versus assumed.** Update it as you go: check off what you finish, add notes where you hit
something worth knowing, and leave the next unchecked step clearly actionable for whoever (or
whatever agent) picks this up next.

**Status at a glance:** Phase 0 and Phase 1 done. Phase 2 (RAM budget) in progress: dropping
`FX_DELAY`, merging the two reverb instances, and switching to `ram_layout = "packed"` took the
real, measured overflow from 576,420 bytes down to **73,076 bytes** -- see Phase 2 below for the
remaining options (reusing the SEL preview's arena alone would more than close it) and the
decision still needed before it actually fits.

---

## Phase 0 — Environment prerequisites

- [x] **Podman installed and running.** `podman machine init` + `podman machine start` done.
      A `docker` shim (`/opt/homebrew/bin/docker` → `podman`) is in place so `tools/build.py`'s
      existing hardcoded `docker`-named subprocess calls work without any script changes.
- [x] **JieLi toolchain fetched**, via `tools/get_toolchain.sh`. Lives at
      `~/.jieli/toolchain` (`JIELI_TOOLCHAIN=$HOME/.jieli/toolchain`). Confirmed it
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
from 168,244 down to **73,076 bytes (~71.4 KiB)** -- real numbers from a real link, not the
"should comfortably close it" guess an earlier version of this doc made before actually trying it.
Kept (`ram_layout = "packed"` is in `fm1.toml` now; it's a no-op on host/web, confirmed) since it's
a straightforward win either way. Remaining levers, roughly in order of how little they cost the
instrument -- now only ~71 KiB is needed, which the first one below covers with room to spare:
- `sel_prev_plaits` (32 KiB, zero audible cost if done carefully) could reuse one of the real
  `voices[]` arenas for its preview render instead of carrying a dedicated fifth one — needs a
  check that the SEL-screen preview never renders concurrently with that voice actually playing a
  note, which it may well do today (not yet verified either way). Not quite enough alone
  (73,076 bytes needed, 32 KiB = 32,768 bytes found), but close, and free of audible cost.
- Shortening `grain_buf`'s max time (currently 1.0 s) by even a small amount closes the rest: only
  ~40 KiB off the current 172.3 KiB (down to roughly a 0.77 s buffer) combined with the
  `sel_prev_plaits` reuse above would clear the remaining 73,076 bytes with margin, a much smaller
  cut than trimming the buffer on its own would need.
- Dropping `POLY` from 4 to fewer voices saves 32 KiB (32,768 bytes) per voice removed but directly
  sets maximum polyphony — likely the most user-visible of all these levers; one voice fewer
  alone would almost exactly close the remaining gap too, if that trade-off is preferred over
  shortening the grain buffer.

- [x] Got the actual `.bss`/`.pool` usage from a real link (not estimated).
- [x] Dropped `FX_DELAY` and merged the two `reverb_plate_t` instances into one (user's decision,
      confirmed by relinking): overflow 576,420 -> 168,244 bytes.
- [x] Switched `ram_layout = "packed"` in `crescent/fm1.toml` (confirmed a no-op on host/web,
      confirmed by relinking on device): overflow 168,244 -> **73,076 bytes**.
- [ ] **Decide the remaining lever(s)** to close the last 73,076 bytes: the `sel_prev_plaits`
      arena-reuse (32,768 bytes, no audible cost) plus a modest `grain_buf` trim (~40 KiB off its
      1.0 s) would clear it with margin; alternatively dropping `POLY` by one voice (32,768 bytes)
      gets most of the way there too. Needs the user's call, not a mechanical default.
- [ ] Apply the chosen trim(s), relink, confirm it fits with reasonable headroom.
- [ ] Record the final numbers here once resolved, so nobody re-litigates buffer sizes from
      scratch later.

---

## Phase 3 — CPU / real-time budget

**Not started, and currently unmeasurable** — no real hardware has been involved in this project
at any point, so there's no reference for the chip's actual real-time audio budget (clock speed,
per-block deadline). The host simulator's "0.2-0.5% of real time" figures are desktop-CPU numbers
and tell us nothing about the embedded target.

- [ ] Once there's a real device build (Phase 1) and it fits in RAM (Phase 2), the only honest way
      to check this is on actual hardware: flash a build, watch for audio dropouts/xruns
      (`plat.h`'s stats — `plat_cpu_pct`, `plat_xruns` — are exactly for this) under worst-case
      load (4 voices, a CPU-heavy Plaits engine like String or Grain, Raintree running, a granular
      FX active).
- [ ] If it's too hot: KARMA's own build profiles individual engines and selectively promotes the
      expensive ones to `-O2` (see `CXX_FAST` in its `tools/build.py`) rather than optimizing
      everything uniformly — a reasonable model to follow here too if needed.
- [ ] Record actual measured numbers here once they exist. Until then, don't trust any CPU
      assumption carried over from host-sim testing.

---

## Phase 4 — Package and flash safety

**Not started** (depends on Phases 1-3).

- [ ] Produce a real `.fwsc` package (`tools/build.py`'s packaging step — check `--package` or
      equivalent, same as every other fm1-base-derived firmware in this ecosystem).
- [ ] Sanity-check the update loader / rescue path is untouched by any of this work (app-level
      changes shouldn't affect it, but confirm rather than assume) — the rescue mechanism (hold
      **OCT-** at power-on for update-only mode; automatic fallback there after two boot crashes)
      is the actual safety net for everything above, so it's worth being sure it's intact before
      the first real flash.
- [ ] Document the exact flash command here (`tools/fm1_install.py build/crescent.fwsc` or
      whatever the real invocation turns out to be) once there's something to flash.

---

## Phase 5 — Real hardware verification

**Not started; requires the user's physical FM-1 connected via USB** — no agent can do this step
remotely. Once Phase 4 produces a package:

- [ ] User flashes it (with the exact command Phase 4 documented).
- [ ] Confirm boot, confirm audio across a few SEL algorithms (including at least one Plaits
      engine and one stand-in oscillator), confirm no crashes/xruns under the Phase 3 worst-case
      scenario, confirm all 9 screens render correctly on the real panel.
- [ ] Record what actually happened here, including anything that worked on host/web but not on
      hardware — that's exactly the kind of gap this whole document exists to catch early next
      time.
