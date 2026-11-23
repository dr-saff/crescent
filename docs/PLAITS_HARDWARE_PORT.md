# Porting Plaits to real FM-1 hardware: what's done, what isn't

Written for whoever (human or agent) picks up the task of getting the six Plaits engines in
`lib/plaits_voice.h` actually running on a physical FM-1, as opposed to the host simulator or
the browser emulator. Status as of the Crescent alpha: **host and web only, verified; the real
device path is unbuilt and unverified.**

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

### 1. `tools/build.py` has no C++ support for the firmware/device target

C++ compilation (`fm1.toml`'s `cxx = [...]`) was only wired into the `--host` (system `clang++`)
and `--web` (emscripten `em++`) build paths — confirmed in the script's own docstring ("C++
sources to compile and link alongside the app's C (host and web so far..."). There is no
`clang++` invocation anywhere in the firmware-build function. Extending it is real, scoped work:
mirror KARMA's proven recipe —

```
-target pi32v2 -Os -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit
-std=c++11 -w
```

plus a handful of hand-written shim headers (`algorithm`, `cmath`, `cstdio`, `cstdlib`,
`cstring`) covering whatever subset of each Plaits/stmlib source actually `#include`s, passed via
`-isystem` — the JieLi toolchain ships `pi32v2/bin/clang++` but no real libstdc++. KARMA's own
`firmware/cxx/` is the reference for what's actually needed; don't guess the header contents
upfront, compile and see what's missing.

### 2. None of this has ever been compiled against the real JieLi pi32v2 toolchain

Not once, in this whole project. Host and web are both full, unconstrained C++ environments
(real STL, real heap, exceptions available even if unused) — something that happens to lean on a
feature outside the minimal shim scope above will compile fine there and silently fail only once
someone tries the real toolchain. There has also never been a Docker/JieLi toolchain set up in
this project's development environment at all, so this is a from-scratch verification step, not
a quick check.

### 3. The 32 KiB arena was sized by testing on host, not against real device RAM

Two of the six wired engines already needed more scratch space than a glance at their own code
suggested — `WavetableEngine::LoadUserData()` writes `kNumBanks*kNumWavesPerBank` (4*64=256)
pointers into a `wave_map_` it only allocates `kNumWavesPerBank` (64) slots for (harmless on real
Plaits hardware's much bigger shared pool; not on a tightly-sized arena), and `StringEngine`'s
three physically-modelled strings need roughly 16 KiB total, not the ~1 KiB its own two
`Allocate` calls suggest. `PLAITS_VOICE_BYTES` was raised to 32 KiB to give enough headroom that
this stopped mattering — on host. Real FM-1 RAM budget (how much is actually free for this,
alongside four voices, the rest of the app, and whatever else fm1.toml turns on) has never been
established anywhere in this project. Check it before assuming 32 KiB × however many voices fits.

### 4. Only 6 of Plaits' 16 engines are wired

Virtual Analog, Waveshaping, FM, Grain, Wavetable, String — chosen for spread across character
(analog, waveshaping/folding, FM, granular/formant, wavetable, physical modelling), not
completeness. The other ten (Additive, Chord, Speech, Swarm, Noise, Particle, Modal, the three
percussion engines) are a straightforward addition via the identical pattern in
`crescent/plaits_wrap.cc` once the above is sorted — same wrapper technique, just more `case`
branches.

## Summary for whoever's planning the work

The interface is a safe, ready target to build app code against today. Getting it onto real
hardware is a separate, genuine bring-up task: extend the build script's C++ support to the
device target, discover the real toolchain's STL gaps empirically (budget real time for this),
and verify the RAM budget on an actual unit — on top of whatever screen/UI work the port is
otherwise scoped to.
