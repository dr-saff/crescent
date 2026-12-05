#!/usr/bin/env bash
# SPDX-License-Identifier: MPL-2.0
# One-command Crescent FM-1 hardware stress test + USB audio capture + crash check.
# Uses a local .venv in the repo root (bootstrapping it automatically on first run).
#
# Usage:
#   ./tools/run_stress.sh                       # heavy suite -> stress_runs/<timestamp>
#   ./tools/run_stress.sh --suite all           # all 25 osc + 7 fx + heavy combos
#   ./tools/run_stress.sh --baseline-dir DIR    # compare against a prior stress_runs/<...>
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

VENV="$ROOT/.venv"
PY="$VENV/bin/python"

if [ ! -x "$PY" ]; then
    echo "Creating local Python virtualenv at $VENV ..."
    python3 -m venv "$VENV"
fi

if ! "$PY" -c "import mido, rtmidi, sounddevice, numpy" >/dev/null 2>&1; then
    echo "Installing Python dependencies into $VENV ..."
    "$PY" -m pip install --quiet --upgrade pip
    "$PY" -m pip install --quiet mido python-rtmidi sounddevice numpy
fi

HAS_SUITE=0
HAS_OUT=0
for arg in "$@"; do
    case "$arg" in
        --suite|--suite=*) HAS_SUITE=1 ;;
        --out-dir|--out-dir=*|--analyze-only|--analyze-only=*) HAS_OUT=1 ;;
    esac
done

EXTRA=()
if [ "$HAS_SUITE" -eq 0 ]; then
    EXTRA+=(--suite heavy)
fi
if [ "$HAS_OUT" -eq 0 ]; then
    OUT_DIR="stress_runs/$(date +%Y%m%d_%H%M%S)"
    EXTRA+=(--out-dir "$OUT_DIR")
fi

echo "Running Crescent FM-1 stress test..."
"$PY" tools/fm1_stress_test.py "${EXTRA[@]}" "$@"

echo ""
echo "Checking FM-1 flash crash log..."
"$PY" tools/fm1_remote.py crashes
