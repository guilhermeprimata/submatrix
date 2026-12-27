# SUBMATRIX v2.0.0 — TB-303 Acid Line Generator (`FM-1_730`)

**Random Acid Line Generator & Live CHOP Synthesizer for M-VAVE FM-1**  
*By Projeto Primata AudioTech — Independent Instrument Line (not part of MoonSuite)*

---

## Overview

**SUBMATRIX v2.0.0** transforms the M-VAVE FM-1 into a dedicated, fast-performing **random acid bassline generator** voiced after the classic **Roland TB-303**, paired with Moon-series **27-Key Live CHOP FX**, layered melody/rhythm mutators, and an animated **ACID NEON** interface featuring the audio-reactive **ACID BLOB** mascot.

## Visual Control Map

```text
+-------------------------------- M-VAVE FM-1 --------------------------------+
|  [ALGORITHM]=ACCENT   [PRESETS]=TUNING   [SELECT]=SWITCH PARAM PAGE / SLOT  |
|                                                                             |
|   K1        K2        K3        K4      <- STOPPED: 4 Params of active page |
|  CUTOFF    RESO     ENV MOD   DECAY     <- PLAYING: Classic 303 Filter Row  |
|                                                                             |
|  ALTER MELODY (Weak -> Strong)        ALTER RHYTHM (Weak -> Strong)         |
|  [FX] . [SEL] .. [ENV] ... [LFO] .... [HOME] . [SAVE] .. [ARP] ... [SEQ] .. |
|                                                                             |
|  [GLO]  Tap: New Rhythm (keep notes)  | Hold: New Notes (keep rhythm)       |
|  [REC]  Tap: New Track (your params)  | Hold: Randomize ALL + New Track     |
|  [OCT+] PLAY / Confirm Slot           | [OCT-] STOP / Cancel Slot           |
|  [EDIT] Interactive FM-1 HELP Map     | [PLAY] UNDO (8 levels) / Hold: SPK  |
|                                                                             |
|  27 MUSICAL KEYS = LIVE CHOP FX (Beat-Repeat, Reverse, Tape Stop, DJ FX...) |
+-----------------------------------------------------------------------------+
```

## 5 Parameter Pages (`SELECT` Knob + `K1..K4` When Stopped)

1. **GLOBAL:** `BPM` (60–200), `SWING` (50–75%), `LENGTH` (8/16/32/64), `CMPLX` (motif complexity)
2. **ENVELOPE:** VCA `ATTACK`, `DECAY`, `SUSTN`, `RELSE`
3. **ASPECT:** `WAVE` (Saw ↔ TB-303 Transistor Square), `CONTUR`, `WARM` (Missing-Fundamental FM-1 weight), `SATUR`
4. **PATTERN:** `DENSTY`, `RANGE` (1–3 oct), `SLIDE`, `CHAOS`
5. **AUDIO (1-Knob Macros, 0 = bypass):** `COMP`, `DIST`, `REVERB`, `DELAY`

**During PLAY:** `K1–K4` become `CUTOFF`, `RESO`, `ENVMOD`, `DECAY` while `PRESETS` = `TUNING` and `ALGORITHM` = `ACCENT` (completing all 6 top TB-303 knobs). Hold `EDIT` + turn `K1–K4` to tweak page parameters without stopping playback.

## Save / Load Cassette Slots (`A1..D8`)

Hold **`SAVE`** to open the 32-cassette slot browser:
- **`SELECT`**: Pick slot (`A1..D8`)
- **`SAVE` (tap)**: Toggle `SAVE ↔ LOAD`
- **`OCT+`**: Confirm (commits to A/B CRC32 NOR Flash on save)
- **`OCT-`**: Cancel

## Building & Verification

```bash
cmake -B build/host -G Ninja
cmake --build build/host
ctest --test-dir build/host --output-on-failure
./build/host/tools/smx_verify out/verify_submatrix
```

GitHub Actions (`.github/workflows/ci.yml`) runs ASan/UBSan tests, 200-track acoustic verification, `pi32v2` cross-compilation (`build/submatrix.fwsc`), `verify_fwsc_ota`, and `mul64+ld16` hazard audits.

## License

GPL-3.0 (see [LICENSE](LICENSE) and [NOTICE](NOTICE)). `third_party/felucca-bsp` is MPL-2.0.
