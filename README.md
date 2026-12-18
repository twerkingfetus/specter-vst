# SPECTER 👻

**Atmospheric Sample Processor — VST3 / Standalone**  
_Granular · Shimmer · Tape · Space_

Drop any sample into SPECTER and push it into deep, haunting dungeon atmosphere using four chained DSP engines.

---

## Engines

| Section | What it does |
|---|---|
| **GRAIN** | Granular synthesis — 1–16 simultaneous grains, scatter, pitch spread, position scrub |
| **SHIMMER** | Schroeder FDN reverb with a crossfading pitch shifter (+5th or +octave) in the feedback path — the classic Eno/Lanois shimmer |
| **TAPE** | Crush (bit depth), Saturate (tanh drive), Wow (flutter), Crackle (surface noise) |
| **SPACE** | Auto-pan LFO (equal-power), sub-octave layer (-12 to 0 ST) |

Signal chain: `Granular → Sub layer → Tape → Shimmer → Auto-pan → Master`

---

## Building

**Requirements**
- Windows 10/11 or macOS 12+
- Visual Studio 2022 (Windows) or Xcode 14+ (macOS)
- Git (for FetchContent to pull JUCE automatically)
- Internet connection on first build (JUCE ~100 MB download)

**Windows (VS2022)**
```bat
# From the VS Developer Command Prompt, or any terminal with cmake on PATH:
cd specter-vst
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

The plugin appears at:
```
build\SPECTER_artefacts\Release\VST3\SPECTER.vst3
```

Copy it to `C:\Program Files\Common Files\VST3\` and rescan in your DAW.

**macOS (Xcode)**
```sh
cmake -B build -G Xcode
cmake --build build --config Release
```

**Using VS-bundled CMake (no CMake in PATH)**
```bat
set CMAKE="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
%CMAKE% -B build -G "Visual Studio 17 2022"
%CMAKE% --build build --config Release
```

---

## Parameters

### GRAIN
| Param | Range | Default | Description |
|---|---|---|---|
| SIZE | 10–500 ms | 80 ms | Individual grain length |
| DENSITY | 1–16 | 4 | Simultaneous grains |
| SCATTER | 0–1 | 0.35 | Random position spread around playhead |
| PITCH | 0–100 ¢ | 15 ¢ | Random pitch spread per grain |
| POSIT | 0–1 | 0.5 | Scrub position in sample |
| MIX | 0–1 | 0.8 | Granular output level |

### SHIMMER
| Param | Range | Default | Description |
|---|---|---|---|
| ROOM | 0–1 | 0.6 | Reverb density / size |
| DECAY | 0–1 | 0.5 | RT60 (0.5 s → 15 s) |
| SHIMMER | 0–1 | 0.4 | Pitched feedback amount |
| INTERV | 0=5th, 1=oct | oct | +7 ST (perfect fifth) or +12 ST (octave) |
| MIX | 0–1 | 0.5 | Reverb dry/wet |

### TAPE
| Param | Range | Default | Description |
|---|---|---|---|
| CRUSH | 0–1 | 0 | Bit-depth reduction (1-bit at max) |
| SATUR | 0–1 | 0.2 | tanh soft-clip drive |
| WOW | 0–1 | 0.1 | Pitch/timing flutter depth |
| W.RATE | 0.05–5 Hz | 0.3 Hz | Flutter oscillation speed |
| CRACKLE | 0–1 | 0.05 | Vinyl surface noise density |

### SPACE
| Param | Range | Default | Description |
|---|---|---|---|
| PAN RT | 0.05–3 Hz | 0.15 Hz | Auto-pan LFO speed |
| WIDTH | 0–1 | 0.6 | Stereo pan sweep depth |
| SUB LV | 0–1 | 0.3 | Sub-octave layer level |
| SUB TUN | -24–0 ST | -12 ST | Sub layer transpose |

---

## Presets (manual for now — save via DAW automation)

**DUNGEON DRIFT** — Scatter 0.7, Wow 0.5, Shimmer Decay 0.8, Sub +0.4  
**SHIMMER PAD** — Grain 200ms, Density 8, Shimmer 0.9, Pan Width 0.8  
**TAPE GHOST** — Crush 0.4, Saturate 0.6, Crackle 0.3, Grain Scatter 0.9  
**DEEP SPACE** — Sub -24ST, Shimmer Interval=5th, Grain Density 12, Pan Rate 0.08 Hz  

---

## Architecture

```
                        ┌─────────────────────────────────────────────────┐
  Audio In / Drop Zone  │               SPECTER DSP Chain                  │
         │              │                                                   │
         ▼              │   ┌──────────┐   ┌────────┐   ┌──────────────┐  │
  Sample Buffer ────────┼──►│ Granular │──►│  Tape  │──►│   Shimmer    │  │
                        │   │ Engine   │   │ Degrad │   │   Reverb     │  │
  Sub Layer ────────────┼──►│          │   │        │   │  + Shimmer   │  │
  (pitched copy)        │   └──────────┘   └────────┘   │   Pitch FX   │  │
                        │                               └──────┬───────┘  │
                        │                                       │          │
                        │                               ┌──────▼───────┐  │
                        │                               │   Auto Pan   │  │
                        │                               │     LFO      │  │
                        │                               └──────┬───────┘  │
                        │                                       │          │
                        │                               ┌──────▼───────┐  │
                        │                               │    Master    │  │
                        │                               │  Vol / Mix   │  │
                        └───────────────────────────────┴──────────────┘  │
                                                                 │
                                                            Audio Out
```

---

## Licence

MIT — built on JUCE 7 (GPL-3 / commercial JUCE licence required for commercial distribution).

---

## Roadmap

- [ ] Preset browser (save/load JSON presets)
- [ ] MIDI note trigger (granular playback follows MIDI pitch)
- [ ] Freeze mode (hold reverb tail indefinitely)
- [ ] Spectral freeze (FFT hold — requires FFTW or JUCE FFT module)
- [ ] Multi-layer sample slots (up to 4 samples layered)
- [ ] Visualiser (grain cloud dots, shimmer tail meters)
