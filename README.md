# SUBMATRIX (`FM-1_730`)

**Standalone Monophonic Heavy Bass Synthesizer & Matrix Pattern Sequencer Firmware for M-VAVE FM-1**  
*By Projeto Primata AudioTech — Independent Instrument Line (not part of MoonSuite)*

---

## Overview

**SUBMATRIX** turns the **M-VAVE FM-1** into a dedicated, heavy-hitting monophonic bass synthesizer directly inspired by **Propellerhead Reason's `SubTractor`** patched into a **`Matrix Pattern Sequencer`** + **`RPG-8` Arpeggiator** and **Half-Rack FX**.

Engineered specifically so deep sub-basslines stay **fat, punchy, and clearly audible even on the FM-1's tiny internal speaker** (without ever clipping or over-excursing the cone), while delivering studio-grade low-end weight over headphones and line output.

## Key Features

- **SubTractor-Style Heavy Mono Synth Engine (Pure C11, zero samples/ROMs):**
  - Dual oscillators with **32 band-limited wavetables** (4 mipmap levels each) + classic **SubTractor Phase Offset Modulation** (`OFF`, `SUBTRACT -`, `MULTIPLY x`).
  - Phase-locked dedicated **Sub-Oscillator** (`-1 / -2 oct`, Sine/Tri/Square), **FM (Osc2 → Osc1)**, **Ring Mod**, and colored **Noise**.
  - **Dual ZDF/TPT Filter:** Filter 1 (`LP24` saturated ladder with low-end resonance compensation, `LP12`, `BP12`, `HP12`, `Notch`) + Filter 2 (`LP12/HP12/Notch/BP12`).
  - **3 Exponential ADSR Envelopes** (Amp, Filter, Mod) + **2 Multi-Wave Syncable LFOs** (8 waveforms, Free or Tempo-Synced, 10 targets).
  - **Dedicated Macro Tone Sculpting:** `CUTOFF`, `RESO`, `WARM`, `CONTOUR`, `BRIGHT`, `GLIDE/SLIDE`, `GATE`, `DRIVE`.
- **FM-1 Internal Speaker Psychoacoustics & Cone Protection:**
  - Dual-stage **44 Hz cone-protection HPF** in `FM1 SPK` mode (`32 Hz` full sub in `LINE / PHONES` mode).
  - Parallel **Missing Fundamental Harmonic Exciter** (`40–115 Hz` extractor → phase-coherent 2nd/3rd harmonics `90–340 Hz`) so bass notes stay unmistakably fat on the small built-in speaker.
  - Auto-leveller + speaker-safe brickwall ceiling (`<= -0.15 dBFS / 0.982`).
- **Matrix Pattern Sequencer (`8 / 16 / 32 / 64` steps) + Live Loop Recorder:**
  - Per-step `Note`, `Gate (10–100%)`, `Tie`, `Slide`, `Accent`, `Velocity`, and routable **Matrix CV Curve Lane** (`Stepped` or `Smooth`).
  - **Live Free-Play Loop Overdub (`PLAY + REC`):** Play the FM-1's 27 keys live into the running loop (automatic `TIE` on held notes, `SLIDE` on legato overlap, live CV curve recording on `K1`) or Step-Record while stopped.
- **RPG-8 Arpeggiator (9 Modes):** `UP`, `DOWN`, `UP-DN`, `DN-UP`, `RAND`, `AS PLAYED`, `OCT BOUNCE`, `BASS WALK`, `ACID BOUNCE` (1–4 octaves, synced rates, `LATCH`, plus 1-button **Capture-to-Matrix**).
- **32-Slot Pattern Bank (`A1..D8`) & 32-Entry Pattern Stack (`Pilha de Padrões`):**
  - 16 curated factory bass patterns (`A1..B8`) + 16 empty user slots (`C1..D8`), all editable and persisted to **A/B double-buffered NOR Flash** (`CRC32` verified).
  - Chain up to **32 pattern entries** `[Slot, Repeats 1..16, Transpose -12..+12 st]` in `LOOP` or `HOLD` mode with bar-accurate transitions.
- **Reason Half-Rack FX (100% Bass-Safe):** `SCREAM` Saturation (4 algos), `CF-101` Stereo Chorus (`140 Hz` wet HPF), `DDL-1` Synced Ping-Pong Delay (`180 Hz` feedback HPF), `RV-7` Compact FDN Reverb (`220 Hz` wet HPF) — real auto-bypass at `0%`.
- **64 Heavy Bass Presets (8 Banks × 8)** + Controlled **Micro-Variation Engine** (`Hold GLO`) that mutates timbre while preserving fundamental weight.
- **Propellerhead Reason 240×240 RGB565 Rack UI:** Steel-blue SubTractor faceplates, 3D corner screws, rotary 270° knobs, vertical ADSR faders, backlit green/amber LCDs, dark graphite/wood Matrix LED grid + red CV bars, animated CV/Gate patch-cable splash, and full 41-LED panel feedback.

## Quick Controls

| Control | Action |
|---|---|
| **27 Keys** | Play heavy mono bass live / feed RPG-8 Arp / record into Matrix loop |
| `OCT-` / `OCT+` | Shift keyboard octave (`Hold GLO + OCT` transposes current pattern) |
| `HOME` | SubTractor Performance Faceplate (`Tap`: cycle K1–K4 banks, `Hold`: Matrix) |
| `SEL` | Dual Oscillator & Phase Offset (`On STACK`: add entry to Pattern Stack) |
| `ENV` | Vertical ADSR Sliders (`Tap`: AMP / FLT / MOD / Routing) |
| `LFO` | Dual LFO Rack (`Tap`: LFO 1 / LFO 2, `EDIT`: toggle Free/Sync) |
| `SEQ` | Matrix Pattern Sequencer (`Tap`: subpage, `Hold`: **Pattern Stack**) |
| `ARP` | Enable / open RPG-8 Arpeggiator (`Hold`: toggle Latch, `SAVE`: Capture to slot) |
| `FX` | Reason Half-Rack FX (`Tap`: SCREAM → CF-101 → DDL-1 → RV-7) |
| `GLO` | Global, Speaker Mode & Telemetry (`Hold`: **Generate Brand-New Heavy Bassline**) |
| `PLAY` / `REC` | Start/Stop transport / Arm Live Loop or Step Record (`Hold REC`: Clear pattern) |
| `SAVE` | Save slot/user patch (`Hold`: **Commit all 32 patterns + Stack to Flash A/B**) |
| `PRESETS` / `ALG` / `SELECT` | Browse 64 Presets (or Slots in Matrix) / Tempo BPM / Cursor & Subpage |

## Building & Verification

```bash
# Host build, unit tests & 64-preset multi-band acoustic audit
cmake -B build/host -G Ninja
cmake --build build/host
ctest --test-dir build/host --output-on-failure
./build/host/tools/smx_verify out/verify_submatrix
```

Cross-compilation to `build/submatrix.fwsc` (`FM-1_730`) and `verify_fwsc_ota` verification run automatically in GitHub Actions (`.github/workflows/ci.yml`).

## License

GPL-3.0 (see [LICENSE](LICENSE) and [NOTICE](NOTICE)). `third_party/felucca-bsp` is MPL-2.0.
