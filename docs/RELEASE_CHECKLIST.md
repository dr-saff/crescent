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

---

## Remaining on Your Laptop (requires physical FM-1 and/or `Dr-Saff` GitHub credentials)

- [ ] **1. Hardware smoke test on your physical FM-1**
  ```sh
  git pull
  .venv/bin/python tools/build.py crescent --release 0.1.0
  .venv/bin/python tools/fm1_install.py crescent/build/crescent-0.1.0.fwsc --yes
  ```
  - Check **HOME** `FX (CORE 2)` CPU % under **Cloudy Spectral**, **Cloudy Stretch**, **Cloudy Looping Delay**, and **Cloudy Granular** (+ `OCT-`+`OCT+` Freeze and `ALGORITHM` Pitch).
  - Confirm `GLO -> ABOUT` shows `MADE BY DR. SAFF` and `github.com/Dr-Saff/crescent`.
  - Run a 10–15 min soak test; check `.venv/bin/python tools/fm1_remote.py --port FM-1 log` and `crashes` afterwards.

- [ ] **2. Test the WebAssembly emulator build (`--web`) & RemoteFM1 build (`--rfm1`)**
  *(Emscripten `emcc` is not installed in the remote VM; run locally if Emscripten is installed, or install via `emsdk` / Homebrew `emscripten`.)*
  ```sh
  .venv/bin/python tools/build.py crescent --web --release 0.1.0
  .venv/bin/python tools/build.py crescent --rfm1 --release 0.1.0   # optional, for RemoteFM1 iOS
  ```

- [ ] **3. Decide which internal dev docs to exclude from the public `Dr-Saff/crescent` export**
  - Consider omitting internal working notes (`CLAUDE.md`, `docs/HARDWARE_BRINGUP.md`, `docs/ALPHA.md`, `docs/UI_REDESIGN.md`, `docs/RELEASE_CHECKLIST.md`) from the public `Dr-Saff/crescent` branch, or keeping only clean user-facing docs.

- [ ] **4. Push a scrubbed history (preserving commits) to `Dr-Saff/crescent` using a pseudonymous GitHub account**
  - Rewrite personal author/committer identities and the 2 historical blob leaks (keeping all upstream `fm1-base` authors & commit timestamps intact).
  - Set `git config user.name "Dr. Saff"` and `git config user.email "<pseudonymous email>"`.
  - Note: GitHub's public `/activity` tab and Events API record the **pushing GitHub account** (`actor.login`), so push/release from a separate non-personal GitHub user account added as Owner of the `Dr-Saff` organization rather than your personal GitHub login.

- [ ] **5. Publish GitHub Pages (browser emulator + Web MIDI installer)**
  ```sh
  tools/publish_site.sh crescent 0.1.0 crescent/build/crescent-0.1.0.fwsc
  ```
  - Enable GitHub Pages on `Dr-Saff/crescent` (Source: `gh-pages` branch).
  - Verify `https://dr-saff.github.io/crescent/`, `/emu/`, `/install/`, and `/manual/` all load and play audio.
  - *(Optional)* Copy `web/sampler/` into the site if you want a hosted link to the Web Sample Bank Manager.

- [ ] **6. Create the `v0.1.0` GitHub Release on `Dr-Saff/crescent`**
  - Tag `v0.1.0` on the public commit and attach `crescent-0.1.0.fwsc`, `firmware.json` (and `crescent-0.1.0.rfm1` if built).

- [ ] **7. Submit to FM-1 Firmware Hubs**
  - Verify `id_prefix = "FM-1_90"` does not collide with another listed FM-1 firmware.
  - Submit `https://github.com/Dr-Saff/crescent` (with root `firmware.json` + release tag `v0.1.0`) to **The Firmware Hub**, **RemoteFM1**, and **M-Flasher** (schema documented in `docs/FIRMWARE-JSON.md`).
