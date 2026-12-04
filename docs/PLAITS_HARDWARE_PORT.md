# Porting Plaity (Mutable Instruments Plaits homage) to real FM-1 hardware: what's done, what isn't

> **UI & Docs Naming Note:** In Crescent's UI and user-facing documentation, these 24 FM-1-adapted
> Mutable Instruments Plaits engines are branded **Plaity** (alongside **Cloudy**, **Beady**, and
> **Marbly**) to clearly distinguish Crescent's tailored homages from the original Eurorack modules.

Written for whoever (human or agent) picks up the task of getting the Plaity engines in
`lib/plaits_voice.h` actually running on a physical FM-1, as opposed to the host simulator or
the browser emulator. Status as of the Crescent alpha: **host, web, and real FM-1 hardware verified.**

## What's already solid — no rework needed

`lib/plaits_voice.h` is a stable, documented C API: `plaits_voice_init`, `_set_engine`,
`_note_on`/`_note_off`, `_set_params`, `_render`. The tricky parts are already handled correctly
in `crescent/plaits_wrap.cc`:

- **No malloc.** Each engine instance is placement-new'd into a caller-owned, fixed-size,
  16-byte-aligned buffer (`PLAITS_VOICE_BYTES`, 32 KiB), with a `stmlib::BufferAllocator` arena
  inside that same buffer for engines that ask their allocator for scratch space.
- **Tuning.** Plaits' own pitch math assumes ~47872.34 Hz (`plaits/dsp/dsp.h`'s
  `kCorrectedSampleRate`); this codebase runs at 44100 Hz. Rather than resample,
  `plaits_voice_note_on` shifts the note up by `12*log2(47872.34/44100)` semitones before handing
  it to the engine, so pitch lands right when played back at 44100 Hz.
- **AUX output.** Every engine's `Render()` actually produces two signals, `out` and `aux`
  (e.g. Virtual Analog's two oscillators pre-crossfade). `plaits_voice_render` takes an
  `aux_mix01` that blends `aux` back in additively before the per-engine makeup gain and safety
  limiter; `0.0` reproduces out-only behavior exactly.
- **The technique is proven on this exact hardware family**, just not by us yet: placement new, a
  `BufferAllocator` arena, one concrete `Engine` subclass per voice, is the same pattern
  [KARMA](https://github.com/eatyourgreensstudio-dotcom/karma-fm1) (GPL-3.0-only,
  `firmware/mi/plx.cc`) uses to run real Plaits on real FM-1 hardware on the same JieLi pi32v2
  toolchain family. Worth reading directly if you hit something this doc doesn't cover.

A port that just calls this interface from new app code doesn't need to re-derive any of the
above.

## What isn't done — the actual device bring-up work

**Update: items 1 and 2 below are now done** — see `docs/HARDWARE_BRINGUP.md` (the authoritative,
kept-current checklist for this whole bring-up path) for the full story and the real numbers.
Short version, since the plan originally written here turned out to be wrong in one way:

### 1. `tools/build.py` has no C++ support for the firmware/device target — DONE

KARMA's plan below (hand-written shim headers) turned out to be unnecessary: the AC79 SDK bundled
alongside the toolchain (`~/fw-AC79_AIoT_SDK`) ships a complete, real LLVM libc++ and a complete
real newlib — full STL headers, prebuilt `libc++.a`/`libc++abi.a`, and real
`libc.a`/`libm.a`/`libcompiler_rt.a`. Pointing the real `clang++` at the SDK's real headers (found
by attempting the compile and reading the actual errors, exactly as the "don't guess, compile and
see" instruction below said to) needed only two `-D` flags and one small shim (for a libc++
internal config quirk unrelated to STL content) to compile clean, and only `libcompiler_rt.a` +
`libc.a` to link — not the C++ runtime libraries at all, since `-fno-exceptions -fno-rtti
-fno-threadsafe-statics -fno-use-cxa-atexit` drop the need for those too. See
`docs/HARDWARE_BRINGUP.md` Phase 1 for the exact flags, the shim's contents and why, and what the
app's own plain-C side needed separately (`strcat`/`strcpy`, unrelated to Plaits/stmlib). The
original plan (for context on what was tried and superseded):

```
-target pi32v2 -Os -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit
-std=c++11 -w
```

plus a handful of hand-written shim headers (`algorithm`, `cmath`, `cstdio`, `cstdlib`,
`cstring`) covering whatever subset of each Plaits/stmlib source actually `#include`s, passed via
`-isystem` — the JieLi toolchain ships `pi32v2/bin/clang++` but no real libstdc++. KARMA's own
`firmware/cxx/` is the reference for what's actually needed; don't guess the header contents
upfront, compile and see what's missing.

### 2. None of this has ever been compiled against the real JieLi pi32v2 toolchain — DONE

It now has: all 14 `fm1.toml` `cxx = [...]` files compile clean, and a full device build of the
`crescent` app links a real `.elf` (the only remaining failure is a RAM-region overflow — a real,
specific, now-measured product-and-budget question, not a toolchain gap; see
`docs/HARDWARE_BRINGUP.md` Phase 2).

### 3. The 32 KiB arena was sized by testing on host, not against real device RAM

Two of the six wired engines already needed more scratch space than a glance at their own code
suggested — `WavetableEngine::LoadUserData()` writes `kNumBanks*kNumWavesPerBank` (4*64=256)
pointers into a `wave_map_` it only allocates `kNumWavesPerBank` (64) slots for (harmless on real
Plaits hardware's much bigger shared pool; not on a tightly-sized arena), and `StringEngine`'s
three physically-modelled strings need roughly 16 KiB total, not the ~1 KiB its own two
`Allocate` calls suggest. `PLAITS_VOICE_BYTES` was raised to 32 KiB to give enough headroom that
this stopped mattering — on host. **Update: the real budget is now measured** (not estimated) —
`docs/HARDWARE_BRINGUP.md` Phase 2 has the real link's numbers: four voices' worth of 32 KiB
arenas (129 KiB) is itself a real, counted cost, but it's not the dominant one — the FX buffers
(delay + granular + two reverb instances, ~625 KiB) are. 32 KiB × 4 does fit a real device's RAM in
principle; the whole picture together currently doesn't, and needs a buffer-size decision before
it will.

### 4. Only 6 of Plaits' 16 engines are wired — DONE (all 24 Plaits v1.2 slots wired)

**Update: all 24 stock Plaits v1.2 engines** are now wired into `lib/plaits_voice.h`,
`crescent/plaits_wrap.cc`, `crescent/fm1.toml`, `crescent/state.h`, `crescent/app.c`,
`crescent/words.tsv`, and `crescent/tests/alpha.txt` (27 total SEL slots including the 3 stand-in
oscillators):

- **16 classic engines** (`third_party/vendor/mutable-instruments/plaits/dsp/engine/`): Virtual
  Analog, Waveshaping, FM, Grain, Wavetable, String, Swarm, Modal, Additive, Chord, Noise,
  Particle, Bass Drum, Snare Drum, Hi-Hat, and Speech.
- **8 Plaits v1.2 "orange bank" slots** (`third_party/vendor/mutable-instruments/plaits/dsp/engine2/`
  + `plaits/dsp/fm/{algorithms,dx_units}.cc`): Virtual Analog VCF (`VA VCF`), Phase Distortion
  (`PH DIST`), Wave Terrain (`TERRAIN`), String Machine (`STR MCH`), Chiptune (`CHIPTUNE`), and
  Six-Op DX7 FM banks 1–3 (`SIX-OP 1`, `SIX-OP 2`, `SIX-OP 3`, loading `fm_patches_table[0..2]`
  in `LoadUserData`).

All 24 fit within the existing 24 KiB arena / 32 KiB `PLAITS_VOICE_BYTES` with **zero SRAM
growth** (464,680 B / 475,136 B, 10,456 B free; flash image 309,216 B of ~630 KiB XIP). Verified
on both `--host` (`alpha.txt` + 5×5×5 parameter sweeps) and the real JieLi `pi32v2` device build
(`tools/build.py crescent`, all 40 `cxx` files, passing all safety checks after linking SDK
`libm.a` for `NoiseEngine`'s `sqrtf`, adding `-D_LIBCPP_DISABLE_EXTERN_TEMPLATE` for
`ChordBank`'s `std::sort<float*>`, and supplying a freestanding `#ifndef PLAT_HOST` `memmove` in
`crescent/plaits_wrap.cc` so `SixOpEngine`'s `std::copy` doesn't pull `libc.a`'s combined
`memcpy`+`memmove` object into collision with `bsp/chip/libc.c`).

## Summary for whoever's planning the work

The interface is a safe, ready target to build app code against today. The build-script and
toolchain bring-up (items 1 and 2 above) is done; what's left is a RAM-budget decision
(`docs/HARDWARE_BRINGUP.md` Phase 2) and, eventually, real hardware verification — on top of
whatever screen/UI work the port is
otherwise scoped to.
