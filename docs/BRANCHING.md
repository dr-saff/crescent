# Crescent Branching, Channels & Multi-Agent Workflow

Crescent (`dr-saff/crescent`) uses a **two-branch, dual-channel model** so stable releases and experimental feature development never interfere with each other — even when multiple agents or sessions work on the repo in parallel.

---

## 1. The Two Branches

| Branch | Channel | What Belongs Here | Public URLs |
| --- | --- | --- | --- |
| **`main`** | **Stable** | Bug fixes, small incremental improvements, documentation updates, and numbered releases (`vX.Y.Z`). | [Site](https://dr-saff.github.io/crescent/) · [Stable Installer (`/install/`)](https://dr-saff.github.io/crescent/install/) · [Emulator (`/emu/`)](https://dr-saff.github.io/crescent/emu/) |
| **`dev`** | **Unstable / Dev** | Brand-new full features under active development and debugging (e.g. new oscillators, new FX, new sequencers). | [Dev Installer (`/install-dev/`)](https://dr-saff.github.io/crescent/install-dev/) · [Dev Emulator (`/emu-dev/`)](https://dr-saff.github.io/crescent/emu-dev/) |

### Strict Rules for Agents

1. **Always check your active branch first (`git branch --show-current`)** before editing or committing:
   - Working on **bug fixes or small incremental features** → commit to **`main`**.
   - Working on **new major features (new oscillators, effects, sequencers, or anything explicitly experimental)** → work on **`dev`**.
2. **Never merge `dev` into `main` on your own.**
   - Features on `dev` stay on `dev` until the user explicitly decides they are ready to graduate to stable — even if one or more numbered stable releases (`v1.1.1`, `v1.2.0`, …) are cut from `main` in the meantime.
   - When a single feature is ready to graduate while other experimental work remains on `dev`, promote **only that feature** to `main` (e.g. via `git cherry-pick` or a scoped patch/PR), not the entire `dev` branch.
3. **Always rebase `dev` on top of `origin/main` (never merge `main` into `dev`)** (`git fetch origin && git checkout dev && git rebase origin/main`, then `git push --force-with-lease origin dev`) so `dev` stays a clean linear commit stack on top of `main`.
4. **Never cut a numbered release (`vX.Y.Z`) unless explicitly asked**, and **only cut numbered releases from `main`** (never from `dev`).
5. **Do not overwrite `dev`'s `/install-dev/` build from `main`.**
   - When pushing small fixes to `main` between numbered releases, just `git push origin main` — do **not** run `publish_site.sh crescent unstable` from `main`, or you would replace `dev`'s experimental `latest (unstable)` firmware with `main`!

---

## 2. How `gh-pages` Channel Isolation Works

[`tools/publish_site.sh`](../tools/publish_site.sh) and [`tools/make_site.py`](../tools/make_site.py) keep the stable and dev channels strictly isolated on `gh-pages`:

### Publishing a Dev / Unstable Build (from `dev`)
```bash
git checkout dev
git fetch origin
git rebase origin/main

# 1. Run all host tests + verify FM-1 build
python3 tools/build.py crescent --host
mkdir -p /tmp/crescent_test_out
for t in crescent/tests/*.txt; do
  crescent/build/host/crescent_host "$t" /tmp/crescent_test_out || exit 1
done

# 2. Push rebased dev and publish the dev channel
git push --force-with-lease origin dev
sh tools/publish_site.sh crescent unstable
rm -rf crescent/web
```

What this updates on `gh-pages`:
- **Updates:** `firmware/crescent-latest-unstable.fwsc`, `firmware/releases.json`, `install-dev/index.html` (defaults to `latest (unstable)` with a `DEV` banner), `install/index.html` (updates the dropdown entry while **still defaulting to the latest stable numbered release**), and `emu-dev/` (dev WASM emulator).
- **Preserves untouched:** `index.html`, `img/`, `manual/`, `emu/`, `sampler/`, `presets/`, and all numbered `firmware/crescent-X.Y.Z.fwsc` / `.rfm1` files.

### Cutting a Numbered Stable Release (from `main`, only when requested)
```bash
git checkout main
# 1. Verify all host tests pass & docs/CHANGELOG.md are updated
# 2. Tag and push main
git tag -a vX.Y.Z -m "Crescent vX.Y.Z"
git push origin main vX.Y.Z

# 3. Build RemoteFM1 package + publish stable site
python3 tools/build.py crescent --rfm1 --release X.Y.Z
sh tools/publish_site.sh crescent X.Y.Z
rm -rf crescent/web

# 4. Create GitHub Release (linking to gh-pages firmware URLs)
#    .github/workflows/attach-release-assets.yml automatically attaches
#    crescent-X.Y.Z.fwsc and crescent-X.Y.Z.rfm1 from gh-pages/firmware/
#    on `release: published` so The Firmware Hub & GitHub Releases stay in sync.
gh release create vX.Y.Z --title "Crescent vX.Y.Z" --notes "..."
```

What this updates on `gh-pages`:
- **Updates:** `firmware/crescent-X.Y.Z.fwsc`, `firmware/crescent-X.Y.Z.rfm1`, `firmware/releases.json`, `index.html`, `img/`, `manual/`, `emu/`, `sampler/`, `presets/`, and `install/index.html` (now defaults to **`X.Y.Z`**).
- **Preserves untouched:** existing `firmware/crescent-latest-unstable.fwsc`, `emu-dev/`, and `install-dev/index.html` (continues defaulting to the preserved `dev` build) — so cutting a stable release never wipes out experimental features incubating on `dev`.
- **Safety guard:** `tools/publish_site.sh` refuses to publish a numbered release if `dev` is checked out (override only with `ALLOW_ANY_BRANCH=1`).
- **Release assets automation:** `.github/workflows/attach-release-assets.yml` listens to `release: published` (plus manual `workflow_dispatch`) and uploads `crescent-X.Y.Z.fwsc` + `crescent-X.Y.Z.rfm1` from `gh-pages/firmware/` onto the GitHub Release via `GITHUB_TOKEN`. Always publish `gh-pages` (step 3) before creating the GitHub Release (step 4).

---

## 3. Parallel / Multi-Agent Coordination

- **Agent A (Maintenance / Small Features on `main`):** Commits bug fixes and small incremental features directly to `main`, verifies all 26+ host tests and FM-1 build (`<= 581,564 B` Flash, `<= 475,136 B` SRAM), and pushes `origin/main`. Cuts numbered releases from `main` when the user asks.
- **Agent B (Major New Features on `dev`):** Checks out `dev`, builds and debugs new oscillators / FX / sequencers on `dev`, always rebases `dev` onto `origin/main` (`git fetch origin && git rebase origin/main`), verifies host tests and FM-1 build, pushes `origin/dev` (`--force-with-lease`), and deploys to `install-dev/` + `emu-dev/` via `sh tools/publish_site.sh crescent unstable`.
- **Shared invariants across both branches:**
  - Never edit `third_party/vendor/mutable-instruments/` or `bsp/`.
  - Never reorder or reuse existing TLV tags (`crescent/preset.h`) or enum values (`crescent/state.h`). Reserve new TLV tags carefully if both branches add persisted settings!
  - All modulators must share the central `LFODEST_*` / `LFODEST_ORDER` / `mod_t` (`MOD_SOURCES`) bus.
  - Never commit `crescent/build/` or `crescent/web/`.
