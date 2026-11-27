# Analog clock into the FM-1 (GLO CLOCK SYNC)

Crescent can follow an analog clock (sync pulses) through the FM-1's TRS MIDI jack. Tried and working on
2026-11-27 with a Bastl Kastle 2.

## On the FM-1

GLO, turn ALGORITHM to **CLOCK**, then turn SELECT to how many pulses the source sends per quarter note:

| Setting | Pulses per quarter note | Typical source |
|---|---|---|
| SYNC 1/4 | 1 | |
| SYNC 1/8 | 2 | Pocket Operator, Volca |
| SYNC 1/16 | 4 | |
| SYNC 24 | 24 | DIN sync |

- The tempo (HOME, GLO TEMPO) follows the pulses, measured over the last ~3 s. The arp, sequencer and LFOs follow
  that tempo.
- When the pulses stop for 2 s, the tempo stays where it was.
- It follows the tempo only. Steps are not locked to the pulses yet, so they may drift slowly over a long run.
- GLO CLOCK also shows the jack live, whatever the setting: TRS PULSES, UART BYTES, the pulse interval and the
  tempo. If TRS PULSES stays at 0, nothing gets through.
- MIDI (GLO CLOCK's other external option) is not followed yet.

## Why a plain mono cable doesn't work

The FM-1's jack is a Type A TRS MIDI **input**: an optocoupler's LED, lit when current flows from the **ring** to
the **tip**. A mono cable puts the pulse on the tip and grounds the ring: current would flow the wrong way, and
the input never sees anything. The pulse has to reach the **ring**, with the **tip** near 0 V.

## Wiring from a Bastl Kastle 2

Two ways that work. Both use the Kastle's patch bay: the SYNC OUT jack's ring is the **SYNC OUT R** patch point.

### A. MIDI cable with a Type B and a Type A adapter (recommended)

```
Kastle SYNC OUT -> Type B adapter -> MIDI DIN cable -> Type A adapter -> FM-1 TRS
Kastle patch bay: -  ->  SYNC OUT R
```

- The B and A adapters together swap tip and ring: the Kastle's clock (its tip) reaches the FM-1's ring, and the
  Kastle's ring reaches the FM-1's tip.
- Patch **−** (about 0 V) into **SYNC OUT R**, which holds the FM-1's tip low. Without it, the ring floats and
  nothing gets through.
- The optocoupler lights **during** each pulse, so the FM-1 sees each pulse's start: the right timing for locking
  steps to the clock later.

### B. A stereo cable and the + patch

```
Kastle SYNC OUT -> stereo (TRS) cable -> FM-1 TRS
Kastle patch bay: +  ->  SYNC OUT R
```

- The ring sits at about 5 V and the tip carries the clock. The optocoupler lights **between** pulses, so the FM-1
  sees each pulse's **end**, a few ms late. That doesn't matter while only the tempo is followed.
- The cable must be stereo all the way: a mono plug, or a Y-splitter with a mono branch, grounds the ring.

### With both

- Leave the Kastle's SYNC IN jack empty: anything plugged into it makes the Kastle wait for an external clock.
- The FM-1's input needs a few milliamps. The Kastle's 5 V patch points drive it fine.

Other clock sources should work the same way. They need to put the pulse on the FM-1's ring with its tip near
0 V. A 5 V clock is safest: a weak, low-voltage pulse may not light the input.

## Clock out of the FM-1: not possible through the jack

The jack's contacts reach only the optocoupler's LED. The chip is on the other, isolated side, so no cable,
adapter or patch can get a clock out of the TRS jack. Possible future routes, not built:

- USB MIDI clock out. It needs a USB host (a computer, a host box) between the FM-1 and the receiver.
- A pulse on one channel of the audio out, Pocket Operator style. That channel is lost to the synth, and the
  level may be too low for a 0-5 V input.

## Implementation

- `device/midi_uart.c` `trs_clock_sample`: counts PH8's falling edges at every 10 kHz timer tick.
- `plat_trs_clock` (`include/plat.h`): reports the count to the app.
- `crescent/hw/trs_line.h`: the pin read. It is vendored, so the build's register check leaves it alone: a
  felucca-bsp helper later.
- `crescent/app.c` `sync_poll`: works out the tempo.
- Test: `crescent/tests/sync.txt`, using the host's `trs BPM PPQN` script command.
- Bring-up notes: `docs/HARDWARE_BRINGUP.md`, Phase 5.
