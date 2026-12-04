# Crescent Public Release Checklist (`Dr-Saff/crescent`)

Living checklist for publishing Crescent publicly under **Dr. Saff** (`https://github.com/Dr-Saff/crescent`),
enabling the browser emulator & Web MIDI installer on GitHub Pages, and listing it on FM-1 firmware hubs.

---

## Completed in VM (ready to pull)

- [x] **Remove personal name / local paths from repo files**
  - Updated `ABOUT` screen URL in `crescent/app.c` to `github.com/Dr-Saff/crescent`.
  - Replaced absolute local macOS home path in `docs/HARDWARE_BRINGUP.md` with `$HOME/.jieli/toolchain`.
  - Updated `crescent/words.tsv` published URL to `https://dr-saff.github.io/crescent/words/`.
  - Verified zero remaining personal name / `/Users/` / `.local` matches across tracked files.
- [x] **Remove unused reference submodules**
  - Removed `third_party/vendor/fm1-amb` (GPL-3.0-only, unused) and `third_party/vendor/daisysp` (MIT, unused) from `.gitmodules`.
  - Only `bsp` (`felucca-bsp`, MPL-2.0) and `third_party/vendor/mutable-instruments` (MIT) remain.
- [x] **Update Open-Source Credits & Licensing**
  - Updated `CREDITS.md`, `LICENSING.md`, `lib/plaits_voice.h`, and `lib/turing_machine.h` with full attributions for `fm1-base`, `felucca-bsp`, `Melodee`, Mutable Instruments (24 Plaity engines + Cloudy DSP + Beady/Marbly homages), Music Thing Modular, Dreadbox/Sinevibes, KARMA, Runions/Lane/Prusinkiewicz, Zavalishin/Simper, and Barlow/Terminus fonts.
  - Dropped the 3 Noise Engineering / Arturia oscillator recreations (`lib/osc_{common,bass,harm,sawx}.h`), leaving 24 Plaity engines + flash-backed Sampler (25 total).
- [x] **Add Firmware Hub metadata & 240×240 showcase screenshots**
  - Populated `title`, `author`, `description`, `tags`, `install`, `site`, `repo`, `screenshot`, `credits` in `crescent/fm1.toml`.
  - Added optimized 240×240 PNG screenshots (`screen.png`, `plaity.png`, `raintree.png`, `cloudy_spectral.png`) in both `docs/img/` and `crescent/docs/img/`.
- [x] **Write public README, landing page, and user manual**
  - Archived upstream `fm1-base` README to `docs/FM1_BASE.md`.
  - Replaced root `README.md` with Crescent's minimal README (feature summary, "Try in your browser" + "Install" links, controls, credits).
  - Added `crescent/site/landing.md` and `crescent/docs/MANUAL.md` for `tools/make_site.py`.
- [x] **Verify release build, schema-valid `firmware.json`, and all 17 host tests**
  - Verified `tools/build.py crescent --release 0.1.0` produces `crescent-0.1.0.fwsc` (`FM-1_90000100`) + zero-warning, schema-valid `firmware.json` (also copied to repo root `firmware.json`) passing all FM-1 safety checks.
  - Verified all 17 host tests pass (`alpha..cloudy`) and `ABOUT` screen renders `github.com/Dr-Saff/crescent`.
- [x] **Scrub git history & publish to `dr-saff/crescent` as `dr-saff`**
  - Rewrote all 68 personal commits to `Dr. Saff <364914343+dr-saff@users.noreply.github.com>` and scrubbed 16 historical file blobs (keeping all 195 commits and upstream `fm1-base` authors intact).
  - Pushed cleanly to `https://github.com/dr-saff/crescent` using the standalone `dr-saff` GitHub account and added Contact links (Elektronauts & YouTube) + 8-screen gallery to `README.md`.
- [x] **Build WebAssembly emulator (`--web`) & publish live GitHub Pages site (`gh-pages`)**
  - Built `crescent/build/emu/app.wasm` (515 KiB) with Emscripten 7.0.1 and published `gh-pages` via `tools/publish_site.sh`.
  - Verified `HTTP 200` on `https://dr-saff.github.io/crescent/`, `/emu/`, `/install/`, and `/manual/`.
- [x] **Verify factory sampler bank licensing**
  - Confirmed all 6 built-in factory instruments (`E.PIANO`, `ORGAN`, `FLUTE`, `CHOIR`, `STRINGS`, `KALIMBA` in `crescent/sampler_bank.h`) are 100% procedurally synthesized from scratch in Python by `tools/pack_samples.py --factory` — zero third-party recordings, completely free to share under MPL-2.0.

---

## Remaining Before v0.1.0 Launch

- [ ] **1. Hardware smoke test on your physical FM-1** *(requires your FM-1)*
  ```sh
  git clone --recursive https://github.com/dr-saff/crescent.git
  # (or switch your local clone remote to https://github.com/dr-saff/crescent.git)
  .venv/bin/python tools/build.py crescent --release 0.1.0
  .venv/bin/python tools/fm1_install.py crescent/build/crescent-0.1.0.fwsc --yes
  ```
  - Check **HOME** `FX (CORE 2)` CPU % under **Cloudy Spectral**, **Cloudy Stretch**, **Cloudy Looping Delay**, and **Cloudy Granular** (+ `OCT-`+`OCT+` Freeze and `ALGORITHM` Pitch).
  - Confirm default oscillator boots cleanly on `VIRT AN`, `GLO -> ABOUT` shows `MADE BY DR. SAFF` and `github.com/Dr-Saff/crescent`, and run a 10–15 min soak test (`fm1_remote.py --port FM-1 log` and `crashes`).

- [ ] **2. Curate the built-in factory sampler bank (`crescent/sampler_bank.h`)**
  - Current 6 factory instruments are procedurally synthesized (`tools/pack_samples.py --factory`, 100% free to share under MPL-2.0).
  - Replace/curate with your own recordings or CC0/public-domain WAVs via `web/sampler/index.html` ("Export .H") or `tools/pack_samples.py --pack`, then rebuild the release & republish `gh-pages`.

- [ ] **3. Optional RemoteFM1 build (`--rfm1`) & hosted Web Sample Bank Manager**
  - Test `python3 tools/build.py crescent --rfm1 --release 0.1.0` if targeting RemoteFM1 iOS.
  - Optionally include `web/sampler/` in `gh-pages` so users can customize sample banks directly from the browser.

- [ ] **4. Optional repo hygiene before announcing**
  - Decide whether to keep or remove internal working docs (`CLAUDE.md`, `docs/HARDWARE_BRINGUP.md`, `docs/ALPHA.md`, `docs/UI_REDESIGN.md`, `docs/RELEASE_CHECKLIST.md`).
  - Double-check `id_prefix = "FM-1_90"` against the Firmware Hub list (no collisions found in web search so far).

- [ ] **5. Create the `v0.1.0` GitHub Release on `dr-saff/crescent` & republish `gh-pages` after final tweaks**
  - Tag `v0.1.0` on the final tested commit and attach `crescent-0.1.0.fwsc`, `firmware.json` (and `crescent-0.1.0.rfm1` if built).

- [ ] **6. Submit to FM-1 Firmware Hubs & announce**
  - Submit `https://github.com/dr-saff/crescent` (with root `firmware.json` + `v0.1.0` release) to **The Firmware Hub**, **RemoteFM1**, and **M-Flasher** (schema in `docs/FIRMWARE-JSON.md`).
  - Announce on Elektronauts (`@dr_saff`) and YouTube (`@drsaff`).
