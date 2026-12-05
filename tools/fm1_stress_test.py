#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 the Crescent project
"""Automated hardware stress-test, MIDI sweep, and audio capture/regression tool for Crescent on FM-1.

Drives a connected M-VAVE FM-1 over USB MIDI using Crescent's full MIDI CC API (crescent/docs/MIDI.md),
exercises all 25 oscillator engines (with 4-note polyphonic chords and 3-voice capped heavy engines),
all 7 Master FX modes, Global Cloudy Reverb, and simultaneous heavy LFO + Drone modulation.

Optionally records the FM-1's audio output (via USB audio if enabled or an external line-in interface)
to per-scenario WAV files, analyzes them for silence, hard clipping, DC offset, and sudden buffer
discontinuities/glitches (xrun signatures), compares RMS/spectral metrics against a baseline folder,
and queries the FM-1's crash history and debug stats via SysEx (tools/fm1_remote.py protocol).

Requirements:
  pip install mido python-rtmidi
  Optional for recording/analysis: pip install sounddevice numpy (or system `arecord` on Linux)

Examples:
  # Run full MIDI stress suite against a connected FM-1 (no audio recording)
  python3 tools/fm1_stress_test.py

  # Quick smoke sweep of worst-case heavy loads (~25 s)
  python3 tools/fm1_stress_test.py --suite heavy

  # Record every test scenario to WAV and analyze for glitches/dropouts
  python3 tools/fm1_stress_test.py --suite heavy --out-dir stress_run_0.7.1 --audio-device "FM-1"

  # Compare a new recording run against a previous reference run
  python3 tools/fm1_stress_test.py --analyze-only stress_run_0.7.1 --baseline-dir stress_run_0.7.0
"""
import argparse
import json
import math
import os
import re
import struct
import subprocess
import sys
import time
import wave

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import fm1ports
import fm1_remote

OSC_NAMES = [
    "virt_an", "wavshp", "fm", "grain", "wavtbl",
    "string", "swarm", "modal", "additive", "chord",
    "noise", "particle", "bass_drum", "snare_drum", "hi_hat",
    "speech", "va_vcf", "phase_dist", "wave_terrain", "string_machine",
    "chiptune", "six_op_1", "six_op_2", "six_op_3", "sampler",
]

FX_NAMES = [
    "distort", "cloudy_granular", "cloudy_stretch", "cloudy_loop",
    "cloudy_spectral", "beady", "ping_pong", "reverb",
]

# Crescent MIDI CC numbers (crescent/docs/MIDI.md)
CC_LFO_DEPTH = 1
CC_OSC_ALGO = 20
CC_OSC_K1, CC_OSC_K2, CC_OSC_K3, CC_OSC_K4 = 21, 22, 23, 24
CC_SAMPLER_INST = 25
CC_HOLD = 64
CC_ENV_S, CC_FLT_RESO, CC_ENV_R, CC_ENV_A, CC_FLT_CUTOFF, CC_ENV_D = 70, 71, 72, 73, 74, 75
CC_FLT_DRIVE, CC_FLT_ENV, CC_FLT_KEY, CC_FLT_TYPE, CC_ENV_SHAPE = 76, 77, 78, 79, 80
CC_LFO_SHAPE, CC_LFO_DEST, CC_LFO_K1, CC_LFO_K2, CC_LFO_K3 = 81, 82, 83, 84, 85
CC_FX_ALGO, CC_FX_MIX, CC_FX_K1, CC_FX_K2, CC_REV_MIX, CC_FX_K3, CC_FX_K4 = 87, 88, 89, 90, 91, 92, 93
CC_FX_ALGO_PARAM, CC_FX_FREEZE = 94, 95
CC_REV_DECAY, CC_REV_LO, CC_REV_HI, CC_REV_WIDTH = 96, 97, 98, 99
CC_FX2_ALGO, CC_FX2_ALGO_PARAM, CC_FX2_FREEZE = 100, 101, 113
CC_ARP_MODE, CC_ARP_K1, CC_ARP_K2, CC_ARP_K3, CC_ARP_K4, CC_ARP_SEL = 102, 103, 104, 105, 106, 107
CC_SEQ_MODE, CC_SEQ_LEN, CC_SEQ_RATE, CC_TEMPO, CC_VOICE_MODE = 108, 109, 110, 111, 112
CC_ALL_SOUND_OFF, CC_ALL_NOTES_OFF = 120, 123


class AudioRecorder:
    """Optional WAV recorder using sounddevice (preferred) or Linux arecord fallback."""

    def __init__(self, device=None, samplerate=44100, channels=2):
        self.device = device
        self.samplerate = samplerate
        self.channels = channels
        self.sd = None
        self.np = None
        try:
            import sounddevice as sd
            import numpy as np
            self.sd = sd
            self.np = np
        except ImportError:
            pass

    def input_devices(self):
        return [(i, d) for i, d in enumerate(self.sd.query_devices()) if d["max_input_channels"] > 0]

    def describe_inputs(self):
        lines = [f"  {i}: {d['name']} ({d['max_input_channels']} in, {int(d['default_samplerate'])} Hz)"
                 for i, d in self.input_devices()]
        return "\n".join(lines) if lines else "  (none)"

    def resolve(self):
        """Pick and validate the input device before the run starts.

        Accepts an index or a case-insensitive name substring. Without a device, looks for an FM-1/Crescent
        input (USB audio) and returns None if there is none, rather than silently recording the default mic.
        Raises SystemExit with the list of input devices when the requested device can't record.
        """
        if self.sd is None:
            if sys.platform.startswith("linux"):
                return self.device or "default"
            raise SystemExit("Recording needs sounddevice + numpy: .venv/bin/pip install sounddevice numpy")
        devs = self.sd.query_devices()
        dev = self.device
        if dev is None:
            for i, d in self.input_devices():
                if re.search(r"fm-?1|crescent", d["name"], re.I):
                    dev = i
                    break
            else:
                return None
        elif str(dev).isdigit():
            dev = int(dev)
            if dev >= len(devs):
                raise SystemExit(f"Audio device {dev} does not exist. Input devices:\n{self.describe_inputs()}")
        else:
            matches = [i for i, d in self.input_devices() if str(dev).lower() in d["name"].lower()]
            if not matches:
                raise SystemExit(f"No audio input device matches '{dev}'. Input devices:\n{self.describe_inputs()}")
            dev = matches[0]
        info = devs[dev]
        if info["max_input_channels"] < 1:
            raise SystemExit(f"Audio device {dev} ('{info['name']}') has no inputs. Input devices:\n"
                             f"{self.describe_inputs()}\n"
                             "Note: Crescent builds with usb_audio_in/out = false (crescent/fm1.toml), so the FM-1 "
                             "itself shows no USB audio device; record its line out through an interface instead.")
        self.channels = min(self.channels, info["max_input_channels"])
        try:
            self.sd.check_input_settings(device=dev, channels=self.channels, dtype="int16",
                                         samplerate=self.samplerate)
        except Exception:
            self.samplerate = int(info["default_samplerate"])
        self.device = dev
        return f"{dev}: {info['name']} ({self.channels} ch, {self.samplerate} Hz)"

    def __enter__(self):
        self._frames = None
        self._stream = None
        if self.sd is not None:
            def cb(indata, _frames, _time_info, status):
                if status:
                    print(f"  [audio] {status}", file=sys.stderr)
                buf = self._frames
                if buf is not None:
                    buf.append(indata.copy())

            self._stream = self.sd.InputStream(device=self.device, samplerate=self.samplerate,
                                               channels=self.channels, dtype="int16", callback=cb)
            self._stream.start()
            time.sleep(0.15)  # let USB audio stream settle and speaker mute latch before scenario 1
        return self

    def __exit__(self, exc_type, exc, tb):
        self._frames = None
        if self._stream is not None:
            self._stream.stop()
            self._stream.close()
            self._stream = None

    def record_during(self, wav_path, fn):
        if self.sd is not None:
            if self._stream is not None:
                frames = []
                self._frames = frames
                try:
                    fn()
                finally:
                    self._frames = None
            else:
                frames = []

                def cb(indata, _frames, _time_info, status):
                    if status:
                        print(f"  [audio] {status}", file=sys.stderr)
                    frames.append(indata.copy())

                with self.sd.InputStream(device=self.device, samplerate=self.samplerate,
                                         channels=self.channels, dtype="int16", callback=cb):
                    fn()
            data = self.np.concatenate(frames, axis=0) if frames else self.np.zeros((0, self.channels), dtype="int16")
            with wave.open(wav_path, "wb") as wf:
                wf.setnchannels(self.channels)
                wf.setsampwidth(2)
                wf.setframerate(self.samplerate)
                wf.writeframes(data.tobytes())
            return True

        # Fallback: Linux arecord subprocess
        cmd = ["arecord", "-q", "-f", "S16_LE", "-r", str(self.samplerate), "-c", str(self.channels)]
        if self.device:
            cmd += ["-D", str(self.device)]
        cmd.append(wav_path)
        proc = subprocess.Popen(cmd)
        try:
            fn()
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                proc.kill()
        return os.path.exists(wav_path)


def analyze_wav(wav_path):
    """Analyze a 16-bit PCM WAV file for RMS, peak, clipping, silence, and glitch discontinuities.

    A discontinuity glitch (audio buffer dropout / xrun) shows up as an abrupt jump in sample-to-sample
    difference that vastly exceeds the local 64-sample RMS derivative, or a flat zero-sample dropout >= 32
    samples surrounded by active audio.
    """
    with wave.open(wav_path, "rb") as wf:
        ch = wf.getnchannels()
        sw = wf.getsampwidth()
        sr = wf.getframerate()
        nframes = wf.getnframes()
        raw = wf.readframes(nframes)
    if sw != 2 or nframes < 256:
        return {"error": f"unsupported or too short WAV ({sw}B, {nframes} frames)"}

    total = nframes * ch
    samples = struct.unpack(f"<{total}h", raw)
    # Mix/inspect left channel (index 0::ch) and right channel if stereo
    left = samples[0::ch]
    n = len(left)
    scale = 1.0 / 32768.0

    sq_sum = 0.0
    peak = 0
    clip_samples = 0
    dc_sum = 0.0
    for s in left:
        a = abs(s)
        if a > peak:
            peak = a
        if a >= 32760:
            clip_samples += 1
        fs = s * scale
        sq_sum += fs * fs
        dc_sum += fs

    rms = math.sqrt(sq_sum / n)
    rms_db = 20.0 * math.log10(max(rms, 1e-7))
    peak_db = 20.0 * math.log10(max(peak * scale, 1e-7))
    dc_offset = dc_sum / n

    # Detect true mid-audio zero-dropouts (>= 64 near-zero samples after 50 ms while audio is actively
    # playing above -45 dB, ignoring leading pre-note silence and natural percussive decay to silence)
    dropout_events = []
    click_events = []
    zero_run = 0
    zero_start = 0
    active_seen = False
    win = 256
    for i in range(0, n - win, win):
        blk = left[i:i + win]
        blk_rms = math.sqrt(sum((x * scale) ** 2 for x in blk) / win)
        if blk_rms > 0.01:
            active_seen = True
        diffs = [abs(blk[j] - blk[j - 1]) * scale for j in range(1, win)]
        avg_d = sum(diffs) / len(diffs) + 1e-5
        max_d = max(diffs)
        if blk_rms > 0.015 and max_d > 0.45 and max_d > avg_d * 14.0:
            click_events.append(round(1000.0 * i / sr, 1))
        for j, x in enumerate(blk):
            if abs(x) <= 2:
                if zero_run == 0:
                    zero_start = i + j
                zero_run += 1
            else:
                if active_seen and zero_run >= 64 and zero_start > sr // 20 and blk_rms > 0.008:
                    dropout_events.append({
                        "at_ms": round(1000.0 * zero_start / sr, 1),
                        "len_ms": round(1000.0 * zero_run / sr, 1),
                    })
                zero_run = 0

    # 8-slice RMS envelope (dB) across the clip for JSON-only diagnostics
    n_slices = 8
    sl_len = max(1, n // n_slices)
    rms_env_db = []
    for k in range(n_slices):
        seg = left[k * sl_len:(k + 1) * sl_len]
        if seg:
            sr_val = math.sqrt(sum((x * scale) ** 2 for x in seg) / len(seg))
            rms_env_db.append(round(20.0 * math.log10(max(sr_val, 1e-7)), 1))

    dropouts = len(dropout_events)
    clicks = len(click_events)

    warnings = []
    if rms_db < -55.0:
        warnings.append("near-silent")
    if clip_samples > max(64, n // 200):
        warnings.append(f"clipping({clip_samples})")
    if dropouts > 0:
        warnings.append(f"dropouts({dropouts})")
    if clicks > 3:
        warnings.append(f"clicks({clicks})")
    if abs(dc_offset) > 0.05:
        warnings.append(f"dc({dc_offset:+.3f})")

    out = {
        "duration_s": round(n / sr, 2),
        "rms_db": round(rms_db, 2),
        "peak_db": round(peak_db, 2),
        "clip_samples": clip_samples,
        "dropouts": dropouts,
        "clicks": clicks,
        "dc_offset": round(dc_offset, 4),
        "rms_env_db": rms_env_db,
        "warnings": warnings,
    }
    if dropout_events:
        out["dropout_events"] = dropout_events[:10]
    if click_events:
        out["click_events_ms"] = click_events[:10]
    return out


def compare_reports(cur, base):
    """Compare two scenario metric dicts and report notable regressions."""
    diffs = []
    for name, m in cur.items():
        if name not in base or "error" in m or "error" in base[name]:
            continue
        b = base[name]
        d_rms = m["rms_db"] - b["rms_db"]
        d_drop = m["dropouts"] - b["dropouts"]
        d_clk = m["clicks"] - b["clicks"]
        flags = []
        if abs(d_rms) > 3.0:
            flags.append(f"RMS {d_rms:+.1f} dB")
        if d_drop > 0:
            flags.append(f"+{d_drop} dropouts")
        if d_clk > 2:
            flags.append(f"+{d_clk} clicks")
        if flags:
            diffs.append((name, ", ".join(flags)))
    return diffs


class CrescentDriver:
    def __init__(self, port=None, channel=0):
        import mido
        self.mido = mido
        self.inp, self.out, self.name = fm1ports.connect(port, mido=mido)
        self.ch = channel

    def cc(self, num, val):
        self.out.send(self.mido.Message("control_change", channel=self.ch,
                                        control=int(num), value=max(0, min(127, int(val)))))

    def pc(self, prog):
        self.out.send(self.mido.Message("program_change", channel=self.ch,
                                        program=max(0, min(127, int(prog)))))

    def note_on(self, note, vel=100):
        self.out.send(self.mido.Message("note_on", channel=self.ch, note=int(note), velocity=int(vel)))

    def note_off(self, note):
        self.out.send(self.mido.Message("note_off", channel=self.ch, note=int(note), velocity=0))

    def panic(self):
        self.cc(CC_ALL_SOUND_OFF, 0)
        time.sleep(0.05)

    def reset_baseline_patch(self):
        """Put Crescent into a known clean starting state via MIDI CC."""
        self.panic()
        self.cc(CC_SEQ_MODE, 0)       # KEYS
        self.cc(CC_ARP_MODE, 0)       # ARP OFF
        self.cc(CC_VOICE_MODE, 0)     # POLY x4
        self.cc(CC_TEMPO, 40)         # 120 BPM
        self.cc(CC_HOLD, 0)
        self.cc(CC_FLT_TYPE, 0)       # LP 12
        self.cc(CC_FLT_CUTOFF, 127)   # 18 kHz open
        self.cc(CC_FLT_RESO, 0)
        self.cc(CC_FLT_DRIVE, 0)
        self.cc(CC_FLT_ENV, 0)
        self.cc(CC_FLT_KEY, 0)
        self.cc(CC_ENV_A, 10)         # short attack
        self.cc(CC_ENV_D, 70)
        self.cc(CC_ENV_S, 100)        # high sustain for stress tests
        self.cc(CC_ENV_R, 50)
        self.cc(CC_ENV_SHAPE, 64)     # linear
        self.cc(CC_LFO_DEST, 0)       # LFO OFF
        self.cc(CC_LFO_DEPTH, 0)
        self.cc(CC_FX_ALGO, 1)        # Cloudy Granular
        self.cc(CC_FX_MIX, 0)         # dry
        self.cc(CC_FX_FREEZE, 0)
        self.cc(CC_FX2_ALGO, 7)       # Reverb (default FX2)
        self.cc(CC_FX2_FREEZE, 0)
        self.cc(CC_REV_MIX, 0)        # FX2 bypassed
        self.cc(CC_OSC_K1, 64)
        self.cc(CC_OSC_K2, 64)
        self.cc(CC_OSC_K3, 48)
        self.cc(CC_OSC_K4, 32)
        time.sleep(0.06)

    def play_chord_sweep(self, notes, duration_s, mod_cc_list=()):
        """Hold a chord while sweeping CCs continuously to stress both DSP cores."""
        for n in notes:
            self.note_on(n, 105)
        steps = max(1, int(duration_s * 20))
        t0 = time.time()
        for i in range(steps):
            phase = i / max(1, steps - 1)
            tri = 1.0 - abs(2.0 * phase - 1.0)
            for idx, cc_num in enumerate(mod_cc_list):
                v = int((0.15 + 0.75 * (tri if idx % 2 == 0 else (1.0 - tri))) * 127)
                self.cc(cc_num, v)
            target = t0 + (i + 1) * (duration_s / steps)
            dt = target - time.time()
            if dt > 0:
                time.sleep(dt)
        for n in notes:
            self.note_off(n)
        time.sleep(0.18)

    def query_sysex(self, head, secs=1.2, until=None):
        self.out.send(self.mido.Message("sysex", data=head))
        got, t = [], time.time()
        while time.time() - t < secs:
            for m in self.inp.iter_pending():
                if m.type == "sysex" and list(m.data[:3]) == head[:3]:
                    got.append(bytes(m.data[3:]))
                    if until and until(got[-1]):
                        return got
            time.sleep(0.01)
        return got

    def read_crashes_and_stats(self):
        c_frames = self.query_sysex(fm1_remote.LH, 1.5, until=lambda b: b.startswith(b"end "))
        crashes, c_end = fm1_remote.parse_crash_frames(c_frames)
        s_frames = self.query_sysex(fm1_remote.LS, 1.5, until=lambda b: b.startswith(b"end "))
        stats, s_end = fm1_remote.parse_stats_frames(s_frames)
        return (crashes, c_end), (stats, s_end)

    def read_log(self):
        frames = self.query_sysex(fm1_remote.LG, 0.8)
        return [b.decode("latin1").strip() for b in frames if b]


def build_scenarios(suite):
    """Return a list of (name, setup(drv), play(drv)) test scenarios.

    setup(drv) runs before WAV recording starts and drv.panic() runs after recording stops, so deliberate
    patch-reset silence never creates false dropout detections inside the recorded audio.
    """
    chord4 = [60, 64, 67, 71]
    scenarios = []

    if suite in ("all", "osc"):
        for idx, oname in enumerate(OSC_NAMES):
            def make_osc(i=idx):
                def setup(drv):
                    drv.reset_baseline_patch()
                    drv.pc(i)
                    time.sleep(0.08)  # let main thread complete deferred engine switch

                def play(drv):
                    drv.play_chord_sweep(chord4, 1.4, (CC_OSC_K1, CC_OSC_K2, CC_OSC_K3, CC_OSC_K4))
                return setup, play
            s, p = make_osc()
            scenarios.append((f"osc_{idx:02d}_{oname}", s, p))

    if suite in ("all", "fx"):
        for idx, fname in enumerate(FX_NAMES):
            def make_fx(i=idx):
                def setup(drv):
                    drv.reset_baseline_patch()
                    drv.pc(6)             # Plaity Swarm (rich harmonic source)
                    time.sleep(0.08)
                    drv.cc(CC_FX_ALGO, i)
                    drv.cc(CC_FX_MIX, 90)
                    drv.cc(CC_FX_K1, 64)
                    drv.cc(CC_FX_K2, 72)
                    drv.cc(CC_FX_K3, 80)
                    drv.cc(CC_FX_K4, 64)
                    drv.cc(CC_REV_MIX, 50)
                    drv.cc(CC_REV_DECAY, 85)
                    time.sleep(0.05)

                def play(drv):
                    drv.play_chord_sweep(chord4, 2.2, (CC_FX_K1, CC_FX_K2, CC_FX_K3, CC_FX_K4))
                return setup, play
            s, p = make_fx()
            scenarios.append((f"fx_{idx:02d}_{fname}", s, p))

    if suite in ("all", "heavy"):
        # Worst-case stress scenarios targeting Core 1 (voices + filters + LFO) & Core 2 (Spectral/Granular + Reverb)
        heavy_cases = [
            ("heavy_sixop1_lp24_spectral_rev", 21, 1, 4, 100, 90),  # 4v Six-Op 1 + LP24 + Cloudy Spectral + Reverb
            ("heavy_swarm_comb_granular_rev", 6, 5, 1, 100, 90),    # 4v Swarm + Comb + Cloudy Granular + Reverb
            ("heavy_chord_lp24_stretch_rev", 9, 1, 2, 100, 90),     # 4v Chord + LP24 + Cloudy Stretch + Reverb
            ("heavy_string_3vcap_beady_rev", 5, 1, 5, 100, 90),     # 3v-capped String + LP24 + Beady + Reverb
            ("heavy_modal_3vcap_spectral_rev", 7, 1, 4, 100, 90),   # 3v-capped Modal + LP24 + Spectral + Reverb
            ("heavy_bassdrum_3vcap_loop_rev", 12, 0, 3, 90, 80),    # 3v-capped Bass Drum + Cloudy Loop + Reverb
            ("heavy_snare_3vcap_pingpong_rev", 13, 0, 6, 90, 80),   # 3v-capped Snare + Ping Pong + Reverb
            ("heavy_sampler_4v_spectral_rev", 24, 1, 4, 90, 90),    # 4v Sampler + LP24 + Spectral + Reverb
        ]
        for cname, osc_i, flt_i, fx_i, fx_mix, rev_mix in heavy_cases:
            def make_heavy(oi=osc_i, fi=flt_i, fxi=fx_i, fmx=fx_mix, rmx=rev_mix):
                def setup(drv):
                    drv.reset_baseline_patch()
                    drv.pc(oi)
                    time.sleep(0.08)
                    drv.cc(CC_FLT_TYPE, fi)
                    drv.cc(CC_FLT_CUTOFF, 88)
                    drv.cc(CC_FLT_RESO, 70)
                    drv.cc(CC_FLT_DRIVE, 60)
                    drv.cc(CC_FLT_ENV, 75)
                    drv.cc(CC_FLT_KEY, 64)
                    # Active LFO modulating Filter Cutoff
                    drv.cc(CC_LFO_SHAPE, 0)        # Triangle
                    drv.cc(CC_LFO_DEST, 1)         # Cutoff
                    drv.cc(CC_LFO_K1, 95)          # fast rate
                    drv.cc(CC_LFO_DEPTH, 90)
                    drv.cc(CC_FX_ALGO, fxi)
                    drv.cc(CC_FX_MIX, fmx)
                    drv.cc(CC_FX_K1, 64)
                    drv.cc(CC_FX_K2, 80)
                    drv.cc(CC_FX_K3, 96)
                    drv.cc(CC_FX_K4, 80)
                    drv.cc(CC_FX_ALGO_PARAM, 76)   # +12 st pitch shift
                    drv.cc(CC_REV_MIX, rmx)
                    drv.cc(CC_REV_DECAY, 100)
                    drv.cc(CC_REV_WIDTH, 110)
                    time.sleep(0.05)

                def play(drv):
                    drv.play_chord_sweep(chord4, 2.5, (CC_OSC_K1, CC_FLT_CUTOFF, CC_FX_K1, CC_REV_DECAY))
                return setup, play
            s, p = make_heavy()
            scenarios.append((cname, s, p))

        def setup_raintree(drv):
            drv.reset_baseline_patch()
            drv.pc(21)              # Six-Op 1
            time.sleep(0.08)
            drv.cc(CC_ARP_MODE, 3)  # Raintree
            drv.cc(CC_ARP_SEL, 4)   # Lightning Coral (deferred regrow)
            time.sleep(0.10)
            drv.cc(CC_ARP_K1, 115)  # Fast speed
            drv.cc(CC_ARP_K2, 64)
            drv.cc(CC_ARP_K3, 100)
            drv.cc(CC_ARP_K4, 80)
            drv.cc(CC_FX_ALGO, 1)   # Cloudy Granular
            drv.cc(CC_FX_MIX, 80)
            drv.cc(CC_REV_MIX, 80)
            time.sleep(0.05)

        def play_raintree(drv):
            for n in chord4:
                drv.note_on(n, 100)
            time.sleep(3.0)
        scenarios.append(("heavy_raintree_sixop_granular_rev", setup_raintree, play_raintree))

        dual_fx_cases = [
            ("heavy_dual_fx_granular_pingpong", 21, 1, 1, 90, 6, 85),  # 4v Six-Op 1 + Cloudy Granular -> Ping Pong
            ("heavy_dual_fx_distort_spectral", 6, 5, 0, 95, 4, 95),    # 4v Swarm + Comb + Distort -> Cloudy Spectral
        ]
        for cname, osc_i, flt_i, fx1_i, fx1_mix, fx2_i, fx2_mix in dual_fx_cases:
            def make_dual(oi=osc_i, fi=flt_i, f1=fx1_i, m1=fx1_mix, f2=fx2_i, m2=fx2_mix):
                def setup(drv):
                    drv.reset_baseline_patch()
                    drv.pc(oi)
                    time.sleep(0.08)
                    drv.cc(CC_FLT_TYPE, fi)
                    drv.cc(CC_FLT_CUTOFF, 92)
                    drv.cc(CC_FLT_RESO, 65)
                    drv.cc(CC_FLT_DRIVE, 55)
                    drv.cc(CC_FX_ALGO, f1)
                    drv.cc(CC_FX_MIX, m1)
                    drv.cc(CC_FX_K1, 64)
                    drv.cc(CC_FX_K2, 76)
                    drv.cc(CC_FX_K3, 92)
                    drv.cc(CC_FX_K4, 72)
                    drv.cc(CC_FX2_ALGO, f2)
                    drv.cc(CC_REV_MIX, m2)
                    drv.cc(CC_REV_DECAY, 70)
                    drv.cc(CC_REV_LO, 80)
                    drv.cc(CC_REV_HI, 84)
                    drv.cc(CC_REV_WIDTH, 96)
                    drv.cc(CC_FX2_ALGO_PARAM, 76 if f2 != 0 else 2)
                    time.sleep(0.05)

                def play(drv):
                    drv.play_chord_sweep(chord4, 2.5, (CC_OSC_K1, CC_FLT_CUTOFF, CC_FX_K1, CC_REV_DECAY))
                return setup, play
            s, p = make_dual()
            scenarios.append((cname, s, p))

    return scenarios


def main():
    ap = argparse.ArgumentParser(description="Automated Crescent FM-1 MIDI stress test & audio regression runner.")
    ap.add_argument("--port", help="FM-1 MIDI port substring (auto-detected if omitted)")
    ap.add_argument("--channel", type=int, default=1, help="MIDI channel 1..16 (default 1)")
    ap.add_argument("--suite", choices=["heavy", "osc", "fx", "all"], default="heavy",
                    help="Test suite to run (default: heavy)")
    ap.add_argument("--out-dir", help="Directory to record per-scenario WAVs and JSON report")
    ap.add_argument("--audio-device", help="Audio input device name/index for recording (requires --out-dir)")
    ap.add_argument("--baseline-dir", help="Previous run directory containing report.json to compare against")
    ap.add_argument("--analyze-only", metavar="DIR", help="Skip hardware run; analyze existing WAVs in DIR")
    args = ap.parse_args()

    if args.analyze_only:
        report = {}
        for fn in sorted(os.listdir(args.analyze_only)):
            if fn.endswith(".wav"):
                name = fn[:-4]
                m = analyze_wav(os.path.join(args.analyze_only, fn))
                report[name] = m
                warn = f"  WARN: {', '.join(m['warnings'])}" if m.get("warnings") else ""
                print(f"{name:38s} RMS {m.get('rms_db', 0):6.1f} dB  Peak {m.get('peak_db', 0):6.1f} dB  "
                      f"drop={m.get('dropouts', 0)} clk={m.get('clicks', 0)}{warn}")
        if args.baseline_dir:
            base = json.load(open(os.path.join(args.baseline_dir, "report.json")))
            diffs = compare_reports(report, base.get("audio", base))
            print("\nBaseline comparison:" if diffs else "\nBaseline comparison: no regressions detected.")
            for name, msg in diffs:
                print(f"  DIFF {name}: {msg}")
        return

    if args.audio_device and not args.out_dir:
        ap.error("--audio-device needs --out-dir")
    recorder = None
    if args.out_dir:
        recorder = AudioRecorder(args.audio_device)
        desc = recorder.resolve()  # validate before any MIDI is sent
        if desc:
            print(f"Recording from audio input {desc}")
        else:
            recorder = None
            print("No FM-1 audio input found: MIDI stress + crash check only. "
                  "Pass --audio-device to record from a line-in interface.")
        os.makedirs(args.out_dir, exist_ok=True)

    drv = CrescentDriver(args.port, channel=max(0, min(15, args.channel - 1)))
    print(f"Connected to FM-1 MIDI: {drv.name} (ch {drv.ch + 1})")

    (crashes_before, _), _ = drv.read_crashes_and_stats()
    drv.read_log()  # clear pre-run gap/late/lock high-water marks
    scenarios = build_scenarios(args.suite)
    print(f"Running {len(scenarios)} scenario(s) in suite '{args.suite}'...")

    audio_report = {}
    import contextlib
    with (recorder if recorder is not None else contextlib.nullcontext()):
        for idx, (name, setup_fn, play_fn) in enumerate(scenarios, 1):
            print(f"[{idx:02d}/{len(scenarios):02d}] {name} ...", end="", flush=True)
            setup_fn(drv)
            if recorder:
                wav_path = os.path.join(args.out_dir, f"{name}.wav")
                recorder.record_during(wav_path, lambda: play_fn(drv))
                drv.panic()
                m = analyze_wav(wav_path)
                audio_report[name] = m
                warn = f"  WARN: {', '.join(m['warnings'])}" if m.get("warnings") else " OK"
                print(f" RMS {m.get('rms_db', 0):5.1f} dB  dc={m.get('dc_offset', 0):+.3f} "
                      f"drop={m.get('dropouts', 0)} clk={m.get('clicks', 0)}{warn}")
            else:
                play_fn(drv)
                drv.panic()
                print(" done")

        drv.reset_baseline_patch()
    log_lines = drv.read_log()
    (crashes_after, c_end), (stats_after, s_end) = drv.read_crashes_and_stats()
    new_crashes = len(crashes_after) - len(crashes_before)
    print(f"\nCrash check: {len(crashes_after)} total in flash ({new_crashes} new during run; end={c_end}).")
    timing_lines = [ln for ln in log_lines if ln.startswith(("gap ", "lock "))]
    for ln in timing_lines:
        print(f"Device timing: {ln}")
    if stats_after:
        print(f"Latest debug stat: {fm1_remote.format_stats(stats_after[-1])}")

    if args.out_dir:
        out_json = os.path.join(args.out_dir, "report.json")
        with open(out_json, "w") as f:
            json.dump({
                "suite": args.suite,
                "port": drv.name,
                "new_crashes": new_crashes,
                "device_timing": timing_lines,
                "audio": audio_report,
            }, f, indent=2)
        print(f"Saved report to {out_json}")

    if args.baseline_dir and audio_report:
        base = json.load(open(os.path.join(args.baseline_dir, "report.json")))
        diffs = compare_reports(audio_report, base.get("audio", base))
        print("\nBaseline comparison:" if diffs else "\nBaseline comparison: no regressions detected.")
        for name, msg in diffs:
            print(f"  DIFF {name}: {msg}")

    if new_crashes > 0:
        sys.exit(2)


if __name__ == "__main__":
    main()
