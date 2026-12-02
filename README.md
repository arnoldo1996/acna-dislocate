# ACNA DISLOCATE

**ACNA Audio - Granular manipulation, spectral warping, rhythmic disruption.**

DISLOCATE is a JUCE/C++ VST3 audio effect built around six engines: Buffer, Fragment, Warp,
Shaper, Spectral and Destroy. This repository is the **V1.0 build**: all six engines work end to
end, the modulation matrix is live, pattern banks persist with the session, and the product layer
adds a factory/user preset browser, A/B compare and curve undo. The Windows installer targets the
shared VST3 folder; macOS packaging is intentionally out of scope for this milestone.

![status](https://img.shields.io/badge/status-v1.0-c8ff3d) ![format](https://img.shields.io/badge/format-VST3%20%2B%20Standalone-3fe0d0)

---

## What is implemented

| Engine | Status | Notes |
| --- | --- | --- |
| **01 BUFFER** | **Working** | Preallocated 32 s rolling stereo ring, freeze/hold, one-shot capture, loop (held region), MIDI-gated capture, WAV/AIFF/FLAC import with resampling, live waveform + spectrum taps |
| **02 FRAGMENT** | **Working** | 8 independent lanes, 10-grain pools per lane, independent spawn clock / scan LFO / randomisation, pitch + fine, direction (fwd/rev/alternate/random), grain size, density, jitter, spread, wander, per-lane LP/HP/BP filter, mute/solo |
| **03 WARP** | **Working** | Maps shaper values to playback speed (including reverse), pitch offset and grain-density multiplier; instability drift and chaos variance |
| **04 SHAPER** | **Working** | 5 synchronised lanes (TIME / VOLUME / PITCH / PAN / GRAIN), freehand curve editor, grid snap, step segments, invert / mirror / randomise, 16-slot persistent pattern bank, host-synced rate (1/1 - 1/16), and all four routing positions |
| **05 SPECTRAL** | **Working** | 1024-point STFT with 75% overlap: spectral freeze, bin shift (-24..+24 bins), spectral blur and a Hilbert frequency shifter (+/-1 kHz); reports fixed latency and delays the dry path to match |
| **06 DESTROY** | **Working** | Bitcrush, sample-rate reduction, ring mod, tone, drive, diffusion, feedback delay, soft clip; damage macro scales the destructive stages |
| **ROUTING** | **Working** | Pre-Granular source scrub, Per-Fragment phase-offset lanes, Post-Granular volume/pan only, Global |
| **MODULATION** | **Working** | 6 sources (LFO 1, LFO 2, envelope, random, chaos, macro) x 8 destinations with a click-and-drag bipolar matrix |
| **PRESETS** | **Working** | 10 factory presets plus user presets saved as `.dislocate` files; full state (parameters, curves, pattern bank) is captured |
| **A/B** | **Working** | Two full state slots with toggle and copy; both persist with the session |
| **UNDO** | **Working** | 64-step undo/redo for shaper curve edits, actions and pattern recall |
| **INSTALLER** | **Working** | Inno Setup installer writes `DISLOCATE.vst3` to `C:\Program Files\Common Files\VST3` |

Additional working details:

- Chaos / Instability / Damage macros feed the granular and destroy stages.
- The modulation matrix is audio-connected: destinations change lane position, density, pitch,
  pan, filter cutoff, shaper time, wet mix and destroy damage in real time.
- Host BPM + PPQ sync for the shaper, with free-running fallback when the transport is stopped.
- Click-free shaper volume/pan ramps and smoothed mix / output gain.
- Drag-and-drop-free file import (button + async file chooser) - decoding happens off the audio thread.
- Live waveform, lane markers, shaper phase cursor and a real FFT spectrum analyser.
- Pattern bank slots survive save/reload and host preset changes.
- The spectral engine reports 1151 samples of latency (24 ms at 48 kHz) while enabled, the dry path
  is delayed to match, and the host receives a single PDC value. Bypassed, latency returns to 0.
- Header preset bar: factory/user preset list, previous/next, save, A/B toggle, copy and a menu for
  the preset folder, refresh, delete and reset.
- User presets live in `Documents\ACNA Audio\DISLOCATE\Presets` and store parameters, curves and
  the pattern bank in one file.
- Curve undo/redo accessible from the Shaper page or with `Ctrl+Z` / `Ctrl+Shift+Z` / `Ctrl+Y`.

---

## Screenshots

| Overview | Shaper |
| :--: | :--: |
| ![Overview](docs/images/overview.png) | ![Shaper](docs/images/shaper.png) |
| **Spectral / STFT + Destroy** | **Modulation matrix** |
| ![Spectral](docs/images/spectral.png) | ![Modulation](docs/images/modulation.png) |

Captured from the 1.0.0 standalone with a demo buffer imported. The Shaper image uses the
*Stutter Grid* preset, Spectral uses *Spectral Ruin* and Modulation uses *Broken Transmission*.

---

## Signal flow

```
INPUT (stereo)
  |
  v
[01 BUFFER]        rolling ring / freeze / one-shot / loop / MIDI gate / import
  |
  v
[02 FRAGMENT]      8 lanes x 10 grains, per-lane filter, scan + randomisation
  |  ^
  |  +---- [04 SHAPER] 5 curves -> [03 WARP] speed / pitch / grain density
  v
[05 SPECTRAL]      STFT freeze / bin shift / blur / frequency shift (fixed latency)
  |
  v
[06 DESTROY]       crush -> SRR -> ring mod -> drive -> tone -> diffusion -> delay -> clip
  |
  v
width -> dry/wet -> output gain -> soft limit
  |
  v
OUTPUT
```

The shaper is evaluated at 32-sample control chunks and drives grain spawning; its VOLUME and PAN
lanes are additionally ramped sample-by-sample so gating does not click. Grain playback speed is
computed from the TIME lane (`0.5` = unity, below `0.5` slows to a stop and then reverses) and is
multiplied by the lane direction.

**Routing positions** (Shaper page, `ROUTING`):

| Mode | What the shaper does |
| --- | --- |
| **Pre-Granular** | TIME scrubs the source window before grains are spawned (cloud-level stutters/reverses); PITCH/GRAIN still shape the grains; VOLUME/PAN trim the wet output |
| **Per-Fragment** | Each lane reads the same pattern at a `1/8` cycle offset, so every fragment gets its own time/pitch/grain/volume/pan shape |
| **Post-Granular** | Only VOLUME and PAN are applied, after the grains are summed |
| **Global** | One shared shape for all lanes (default) |

**Modulation** (Modulation page): drag any matrix cell vertically to set a bipolar depth.
`LANE POS`, `GRAIN`, `PITCH`, `PAN` and `FILTER` offset every lane; `TIME` offsets the shaper
curve; `GRAIN MIX` offsets dry/wet; `DESTROY` offsets the damage macro. Right-click or
double-click a cell to clear it. LFO depth defaults to 1.0 so a fresh matrix cell is audible
immediately.

---

## Building

### Requirements

- CMake 3.22 or newer
- A C++20 compiler (Visual Studio 2022 on Windows, Xcode/Clang on macOS)
- Ninja is recommended but not required
- JUCE is fetched automatically by CMake (pinned to 8.0.6) unless you point at a local copy

### Windows (PowerShell helper)

The repository includes a helper that finds CMake and the MSVC environment automatically:

```powershell
.\scripts\build.ps1            # Release VST3 + Standalone
.\scripts\build.ps1 -Tests     # also build the headless DSP smoke test
.\scripts\build.ps1 -Clean     # wipe the build directory first
```

### Manual CMake

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Using a local JUCE checkout (faster, offline):

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR="C:/SDKs/JUCE"
```

Artefacts:

```
build/DISLOCATE_artefacts/Release/VST3/DISLOCATE.vst3
build/DISLOCATE_artefacts/Release/Standalone/DISLOCATE.exe
```

`COPY_PLUGIN_AFTER_BUILD` is off so the build never needs admin rights. Copy `DISLOCATE.vst3`
into `%COMMONPROGRAMFILES%\VST3` (or your DAW's plugin folder) when you want it in a host, or use
the Standalone build for quick testing.

### Tests

The DSP layer has a headless smoke test that exercises curves, the rolling buffer, freeze,
one-shot capture, granular rendering and the destroy chain:

```powershell
.\scripts\build.ps1 -Tests
.\build\DislocateDspTest_artefacts\Release\DislocateDspTest.exe
```

Expected output ends with `PASS (0 failures)`.

### Windows installer

Build the setup executable (Inno Setup 6 required):

```powershell
.\scripts\package.ps1                 # build Release, then compile dist\DISLOCATE-Setup-1.0.0.exe
.\scripts\package.ps1 -SkipBuild      # package the existing Release build
.\scripts\package.ps1 -InstallInnoSetup   # install Inno Setup via winget if needed
.\scripts\package.ps1 -ZipOnly        # portable zip only
```

The installer copies the VST3 bundle to the shared folder:

```
C:\Program Files\Common Files\VST3\DISLOCATE.vst3
```

The standalone application and README are installed to
`C:\Program Files\ACNA Audio\DISLOCATE`, with Start Menu and optional desktop shortcuts. The
installer requires administrator rights (Program Files), registers an uninstaller, and removes the
VST3 bundle on uninstall.

`scripts\package.ps1` also produces `dist\DISLOCATE-1.0.0-portable.zip` with the same VST3 bundle
and standalone for machines that cannot run installers.

For a quick local copy without the installer:

```powershell
.\scripts\install-vst3.ps1
```

`install-vst3.ps1` updates `C:\Program Files\Common Files\VST3\DISLOCATE.vst3` in place. If a DAW
currently has DISLOCATE loaded, Windows locks the DLL: the script reports the holding process
(`tasklist /m DISLOCATE.vst3`) and refuses to do a partial copy. Close the host and run it again.
After updating, rescan plugins in the host if it caches the bundle.

### Documentation screenshots

The editor has development hooks used to regenerate the images above:

```powershell
$env:DISLOCATE_START_PAGE = "2"          # 1..4
$env:DISLOCATE_PRESET = "2"              # factory preset index
$env:DISLOCATE_IMPORT = "C:\path\demo.wav"
$env:DISLOCATE_SCREENSHOT = "docs\images\shaper.png"
```

The snapshot is taken 2.5 seconds after launch and saved at the editor's native size (1280x760),
independent of display scaling or window clipping.

---

## First sound check

1. Launch the Standalone (or insert the VST3 on an audio track) and play something through it.
2. Wait a second - the rolling buffer captures continuously; the waveform paints in.
3. Try the header **PRESET** menu: *Tape Stop*, *Stutter Grid* and *Spectral Ruin* are immediate
   starting points. Use **A/B** to compare two versions and **SAVE** to keep your own.
4. **MIX** starts at 0.75, so you should already hear a granulated version of the input.
5. Raise **L5-L8 VOL** on the overview strips, spread their **POS** values and detune them with
   **PITCH** to hear the polyrhythmic drift.
6. Open **02 SHAPER**, enable **SHAPER ON**, pick **TIME** and drag points below the centre line
   to slow / stop / reverse; drag above for double-time. Switch to **VOLUME** and draw gates.
7. Set **RATE** to `1/8` or `1/16` for stutter patterns. Use **STEP** to make every segment hold.
8. Hit **03 SPECTRAL** for crush / SRR / ring mod / drive / delay damage.
9. Enable **SPECTRAL ON** and freeze a chord or drum hit: **FREEZE** holds the magnitudes, **SHIFT**
   moves partials by bins, **BLUR** smears them and **FREQ SHIFT** pushes everything inharmonic.
10. Store your favourite 5-lane shape: enable **STORE**, click a slot in the (4x4) bank; click it
    again with STORE off to recall.

Freeze, one-shot and MIDI capture:

- **FREEZE** stops capture and holds the last N seconds.
- **MODE = One-Shot** arms a fresh capture; a MIDI note-on (or the CLEAR/trigger from the host)
  restarts it, and it holds once the buffer length has been captured.
- **MODE = Loop** holds the captured region and repeats it.
- **MODE = MIDI Capture** only writes while a MIDI note is held.

> The standalone mutes its audio input by default to avoid feedback loops. Use the standalone
> **Options** button to select an input, or use the VST3 in a DAW.

---

## Interface

- **HEADER** - wordmark, preset browser (factory + user), previous/next, save, A/B toggle, copy and
  a preset menu, plus the four page tabs.
- **01 OVERVIEW** - waveform, buffer mode/length, freeze/clear/import, macros, 8 lane strips and a
  detail row for the selected lane (size, density, rate, scan, fine, pan, wander, jitter, spread,
  filter freq, direction and filter type).
- **02 SHAPER** - lane selector, curve editor, action buttons, pattern bank, shaper on/off, rate
  and per-lane depth.
- **03 SPECTRAL** - FFT analyser, STFT controls (enable, freeze, bin shift, blur, frequency shift)
  with a live latency readout, the destroy chain, and a signal-chain strip showing where the STFT
  sits in the plugin.
- **04 MODULATION** - LFO rate/depth/shape, envelope and random sources, and the interactive
  6 x 8 routing matrix (drag for bipolar depth).

Keyboard `1`-`4` switches pages when the editor has keyboard focus, and `Ctrl+Z` / `Ctrl+Shift+Z`
undo and redo curve edits. The environment hooks used to reproduce the README images are listed
under [Documentation screenshots](#documentation-screenshots).

Design language: Brand System V1 obsidian and carbon panels, restrained copper, dark crimson
as the product secondary, mono readouts and colour-coded lanes. Ctrl+Shift+T cycles Light,
Dark and Technical environments.

---

## Project layout

```
CMakeLists.txt
Source/
  PluginProcessor.*        audio flow, APVTS, host sync, state
  PluginEditor.*           window, header/tabs, page hosting
  Parameters.*             parameter layout + stable IDs
  dsp/
    CircularBuffer.*       32 s absolute-index ring
    BufferEngine.*         capture modes, freeze, import, scope publishing
    FragmentEngine.*       8 lanes / grain scheduler / filters / lane controls
    ShaperEngine.*         5 curves + host-locked phase
    WarpEngine.*           shaper values -> playback frame
    ModulationEngine.*     6 sources -> 8 destinations
    PatternBank.*          persistent 16-slot shaper snapshots
    SpectralEngine.*       STFT freeze / shift / blur / frequency shift
    DestroyEngine.*        destructive chain
    Curve.*                lock-free editable breakpoint envelope
  ui/
    Theme.h, LookAndFeel.* palette + custom drawing
    Controls.*             ParamKnob / ParamToggle / ParamCombo
    PresetBar.*            preset browser + A/B controls
    CurveEditor.*          breakpoint editor
    WaveformDisplay.*      buffer view
    SpectrumDisplay.*      FFT analyser
    Pages.*                four pages + modulation matrix
Presets.*                  factory preset definitions + user preset folder
Tests/
  DspSmokeTest.cpp         headless DSP verification
scripts/
  build.ps1                one-command build helper
  package.ps1              installer + portable zip
  install-vst3.ps1         quick copy into Program Files\Common Files\VST3
installer/
  DISLOCATE.iss            Inno Setup script (VST3 -> {commonpf}\Common Files\VST3)
docs/
  ARCHITECTURE.md          thread model, DSP design, extension points
  images/                  README screenshots (1280x760)
```

---

## Known limitations (next milestones)

- **macOS packaging** is intentionally skipped in this milestone; the code is portable but only the
  Windows installer and portable ZIP are produced.
- **Spectral latency** is constant while the stage is enabled (1151 samples at any sample rate).
  Toggling `SPECTRAL ON` changes latency, so hosts will briefly re-sync PDC when it is switched.
- **Frequency shift** uses a 255-tap Hilbert FIR; its group delay is already included in the reported
  latency, but very fast modulation of the frequency amount can produce zipper artefacts.
- **Preset overwrite** is silent (same name replaces the file); there is no confirmation dialog.
- The plugin currently supports **stereo in / stereo out** only.

Roadmap alignment: V0.1 buffer + 4 lanes, V0.2 8 lanes + randomisation, V0.3 shaper editors and
routing, V0.4 pattern bank + modulation + sync, V0.5 spectral + feedback, V1.0 complete UI +
presets + installers. This build covers **V0.1 through V1.0** for Windows, including the product
layer; macOS packaging and a CI/pluginval pipeline remain out of scope.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the engineering detail.
