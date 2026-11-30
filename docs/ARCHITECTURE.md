# DISLOCATE - Architecture

This document describes how the V0.1 scaffold is put together, why the boundaries sit where they
do, and where the later milestones plug in.

---

## 1. Principles

1. **Nothing allocates, locks or touches disk on the audio thread.** All buffers are preallocated
   in `prepareToPlay`; imports are decoded on the message thread and handed over through a
   single-producer / single-consumer state machine.
2. **One owner per concern.** `BufferEngine` owns capture; `FragmentEngine` owns grain scheduling;
   `ShaperEngine` owns curves; `WarpEngine` maps curves to playback; `DestroyEngine` owns the
   destructive chain. The processor only orchestrates.
3. **The UI never reads DSP internals directly.** It reads atomics and published buffers
   (waveform peaks, analysis ring, regions). The only shared mutable object is `Curve`, which uses
   a version + try-lock snapshot scheme.
4. **Honest placeholders.** Spectral and modulation stages are visible but explicitly labelled as
   reserved instead of shipping fake controls.

---

## 2. Threading model

```
Message thread                          Audio thread
--------------                          ------------
APVTS parameter changes  ------------>  std::atomic<float> raw values (per block)
Curve edits (spin lock)  ------------>  Curve::evaluate() (try-lock snapshot)
File import decode       ------------>  chunked ring copy (state machine)
GUI timer                <------------  waveform scope (double buffer, atomic index)
GUI timer                <------------  analysis ring (array<atomic<float>>)
```

- **Parameters** are read once per block from cached `std::atomic<float>*` pointers. No map lookups
  or string comparisons run in `processBlock`.
- **Curve** stores a fixed-size `Data` block (max 48 points) twice: `editData` (message thread) and
  `liveData` (audio thread). Edits bump a `std::atomic<uint32>` version. The audio thread compares
  versions and copies under `ScopedTryLock`; if the GUI holds the lock it simply keeps using the
  previous snapshot. No allocation, no blocking, no priority inversion.
- **Waveform** publishes 512 min/max bins every ~100 ms. The audio thread writes into the inactive
  of two buffers then flips an atomic index, so the GUI never reads a buffer being written.
- **Analysis** uses a power-of-two ring of `std::atomic<float>`; the GUI copies the newest 2048
  samples and runs its own FFT at 30 Hz.
- **Import** is a three-state machine (`idle -> pending -> consuming -> idle`). The message thread
  decodes and resamples into a dedicated `pendingBuffer` only while the state is idle. The audio
  thread clears the ring and copies up to 65536 samples per block, so a 32 s import completes
  within a few hundred milliseconds and never blocks for the whole file at once. Playback stays
  silent until the copy finishes.

---

## 3. Buffer engine

`CircularBuffer` is a preallocated stereo buffer (32 s at the current sample rate) addressed by
**absolute sample index** (a monotonically increasing `int64` write count). Reads wrap modulo
capacity and use linear interpolation. Absolute addressing means a grain can store a `double`
position and keep reading across ring wrap without extra bookkeeping.

`BufferEngine` decides the **playback region** `[end - length, end)` each block:

| Mode | Capture behaviour | Region |
| --- | --- | --- |
| Rolling | Always writes | Last N seconds up to the write head |
| Freeze | Stops writing while frozen | Snapshot taken when freeze engages |
| One-Shot | Cleared + armed, writes until N seconds captured, then stops | The captured take |
| Loop | Stops writing | Held region, effectively looping under the grains |
| MIDI Capture | Writes only while a MIDI note is held | Last N seconds of gated material |

Transition rule: whenever `hold` becomes true the engine snapshots `(writeCount, min(window, writeCount))`
and keeps it until the hold is released. Imported samples set the region to the whole imported
length and hold it until the buffer is cleared.

`BufferEngine::process` is called before the granular render and receives the input buffer, the
freeze flag, the mode, the window length and the MIDI gate. This ordering keeps the dry copy and
the capture source identical for the whole block.

### One-shot semantics

`triggerOneShot()` sets an atomic request. At the top of the next block the audio thread clears the
ring, sets `oneShotActive` and counts captured samples. When the target length is reached, capture
stops and the region holds. MIDI note-on triggers this automatically while the mode is One-Shot.

### Import resampling

`loadAudioFile` uses `AudioFormatManager` + `AudioFormatReader` on the message thread, caps the
source at 32 s, converts mono to stereo, then linearly resamples `fileSampleRate -> hostSampleRate`
into the pending buffer. (A polyphase resampler is a good later refinement; linear is fine for a
scaffold and cannot produce NaN.)

---

## 4. Fragment engine

Eight lanes, each with:

- a pool of 10 grains (`Grain { pos, inc, age, length, gainL, gainR }`);
- an independent spawn countdown derived from `density * warp.grainMul`;
- a scan LFO (`rate`) driving a sine offset inside the fragment window (`size`);
- an independent `juce::dsp::StateVariableTPTFilter<float>` (LP/HP/BP; notch is mapped to BP for
  now, documented in code);
- randomisation of position, length, pitch, pan and spawn interval from `jitter`, `wander`,
  `spread`, plus the global chaos/instability macros.

### Spawn maths

For lane `l` with region `[start, end)` of length `R`:

```
span      = clamp(R * size, 16, R)
base      = start + R * position - span/2
scan      = sin(scanPhase) * scan * span/2
jitter    = random(-1,1) * span/2 * (jitter + chaos*0.6 + instability*0.4)
pos       = clamp(base + scan + jitter, start, end - 1)
ratio     = 2^((pitch + fine/100 + warpPitch + random*instability)/12)
inc       = ratio * warpRate * direction
length    = grainSize * random(0.6, 1.4)   // samples
gain      = 1 / sqrt(max(1, density * length / sampleRate))
pan       = clamp(lanePan + random * (wander*0.6 + spread*0.4 + chaos*0.3))
```

Grains are windowed with a raised cosine (Hann) and mixed with equal-power pan. Lane volume is
applied after the per-lane filter so the filter never changes the lane's level. Grains with
`|inc| < 1e-4` freeze in place (Warp clamps near-zero speeds to 0.02 anyway).

Because each lane can have a different `rate` and `density`, the lanes drift against one another,
which is the "polyrhythmic phase drift" idea from the design brief. Setting `rate` to irrational
ratios is the quickest way to hear it.

`FragmentEngine::processChunk` renders 32-sample control chunks. The processor evaluates the
shaper at the chunk's phase, asks `WarpEngine` for a frame, and passes in one `LaneControl` per
lane (`WarpFrame` + volume + pan). Volume and pan are ramped from the previous chunk's target per
lane, so gates and pans stay click-free at control rate while still allowing per-fragment shapes.

---

## 5. Shaper and Warp

`ShaperEngine` holds five `Curve` objects and a host-locked phase.

- `cycleBeats` comes from the rate choice: `1/1 -> 4 beats`, `1/2 -> 2`, `1/4 -> 1`, `1/8 -> 0.5`,
  `1/16 -> 0.25`.
- When the transport is playing and PPQ is valid, `phase = fmod(ppq / cycleBeats, 1)` each block,
  so patterns stay aligned to the host timeline across seeks and loops.
- When stopped, the phase free-runs from the last host BPM so the editor cursor keeps moving.
- `phaseAt(offset)` gives sample-accurate phase inside the block without per-sample curve lookups.

`WarpEngine::compute` maps values:

| Curve | Mapping |
| --- | --- |
| TIME | `v >= 0.5: 1 + (v-0.5)/0.5*3` (1..4x); `v < 0.5: 1 - (0.5-v)/0.5*2` (1..-1) |
| PITCH | `(v-0.5) * 2 * 24` semitones |
| GRAIN | `2^((v-0.5) * 4)` density multiplier (0.25..4) |
| VOLUME | applied per sample as a wet gain, blended by `volumeDepth` |
| PAN | applied per sample as equal-power pan, blended by `panDepth` |

`timeDepth`, `pitchDepth` and `grainDepth` blend the mapped value toward neutral. Instability adds
a slow sine drift to speed and pitch; chaos adds per-grain variance.

This is why there is no separate "reverse" parameter: drawing TIME below the stop zone produces
negative rates naturally, and grain direction stacks on top.

### Routing positions

`shaper.position` selects how the shaper output is distributed:

| Value | Mode | Behaviour |
| --- | --- | --- |
| 0 | Pre-Granular | A per-block `preOffset` accumulator advances by `frame.rate * chunk / regionLength`; the offset is passed to `spawnGrain` and wraps inside the region. TIME therefore scrubs the source window at cloud level. PITCH/GRAIN still shape grains; VOLUME/PAN trim the wet sum. |
| 1 | Per-Fragment | Every lane evaluates the curves at `phase + lane/8` and gets its own `LaneControl`, so time, pitch, density, volume and pan differ per fragment. |
| 2 | Post-Granular | The warp frame is neutral; only VOLUME/PAN are applied after the grain sum. |
| 3 | Global | One frame and one volume/pan pair for all lanes. |

Global and Post use the same per-lane control array with identical values, which keeps the signal
path and CPU cost uniform.

---

## 6. Modulation

`ModulationEngine` owns six sources and eight destinations.

**Sources**

- LFO 1 / LFO 2 - sine, triangle, saw, square or sample & hold random, with independent rate and
  depth. Phase advances by `rate * blockSeconds`.
- ENV 1 - envelope follower of the dry input peak, fast attack / slow release.
- RANDOM - sample & hold updated every 0.18-0.53 s.
- CHAOS - the chaos macro (unipolar).
- MACRO - `(damage + instability) * 0.5` (unipolar).

**Destinations and scaling** (applied in `updateLaneParameters` / the render loop)

| Destination | Application |
| --- | --- |
| LANE POS | `+ value * 0.5` on every lane position |
| GRAIN | density `* 2^(value * 2)` |
| PITCH | `+ value * 12` semitones |
| PAN | `+ value` |
| FILTER | cutoff `* 2^(value * 3)` |
| TIME | shaper TIME `+ value * 0.45` before the warp mapping |
| GRAIN MIX | dry/wet `+ value * 0.5` |
| DESTROY | damage macro `+ value` |

Depths are 48 APVTS parameters (`mod.m{source}.{destination}`, range -1..1) so they automate and
persist like any other control. The matrix UI writes them with `setValueNotifyingHost`, so host
automation and undo gestures stay coherent.

The engine runs once per block (sources are control-rate), which is appropriate for LFOs and
envelopes; grain-level variation comes from CHAOS/INSTABILITY instead.

---

## 7. Spectral engine

`SpectralEngine` is a WOLA STFT processor placed between Fragment and Destroy.

- **Analysis**: 1024-point FFT, periodic Hann window, hop 256 (75% overlap). Analysis and synthesis
  windows are both Hann, so the overlap-add gain is `1 / 1.5` (the `2/3` reconstruction constant).
- **Freeze**: while the freeze amount is above zero, magnitudes are held per bin and the phase
  advances at the bin's centre frequency (`2*pi*k*hop/N` per frame). Freeze then crossfades the
  current complex bin against this stable oscillator, so partial tone and partial motion remain.
- **Bin shift**: the positive spectrum is resampled at `k - shiftBins` with linear interpolation,
  then mirrored for Hermitian symmetry. Moving complex bins is a true frequency translation by
  `shiftBins * sampleRate / fftSize` (46.9 Hz per bin at 48 kHz).
- **Blur**: a 1-2-1 magnitude smoothing pass across bins, blended by the blur amount, with the
  original phase retained.
- **Frequency shift**: after the STFT, a 255-tap windowed Hilbert FIR produces the quadrature
  signal; `dry*cos - hilbert*sin` with a shared phase accumulator shifts the whole spectrum by a
  constant Hz amount. The FIR group delay is 127 samples and the dry path is delayed to match, so
  the shifter can be blended and bypassed without alignment changes.

### Latency and dry-path compensation

With one hop of queue priming, the measured impulse delay is `fftSize + hilbertDelay` = 1151
samples, which the engine reports. The processor:

1. calls `setLatencySamples(1151)` only when the stage is enabled (0 when bypassed);
2. resets the engine and the dry delay line on every enable/disable transition;
3. delays the dry signal by the same 1151 samples before the global dry/wet mix, so the plugin's
   dry and wet paths stay coherent under host delay compensation.

The DSP test measures the impulse peak against the reported latency, checks unity reconstruction
through the bypass path, and verifies freeze energy and shifted partials.

---

## 8. Destroy engine

Order matters and is fixed in `DestroyEngine::process`:

```
ring mod (if > 0)  ->  sample-rate reduction  ->  bitcrush  ->  drive (tanh)
   ->  one-pole tone  ->  two allpass diffusers  ->  feedback delay  ->  soft clip
```

- `damage` scales crush depth, SRR factor, drive gain and ring depth, so the macro is audibly
  destructive without changing the base parameter reads.
- SRR uses a sample-and-hold counter with a per-channel hold register; crush quantises to
  `2 / 2^bits` where bits run 16 -> 4.
- The delay line is 750 ms, feedback clamped to 0.92, and mix is applied after the feedback write
  so the tail decays even at high mix.
- Diffusion is two allpass stages (~29 ms and ~47 ms) with coefficient `0.65 * diffusion`.
- The final `tanh` is the only limiter; the processor applies output gain afterwards.

The spectral stage sits before this chain, so freeze and shift feed the destroy processing rather
than being buried under it.

---

## 9. Processor flow

`processBlock`:

1. Clear channels above stereo, copy the dry signal.
2. Read host transport (BPM, PPQ, playing).
3. Parse MIDI: note counting for the capture gate; one-shot re-trigger.
4. Detect the spectral enable transition, reset the STFT/dry delay and report latency.
5. `BufferEngine::process`.
6. Advance LFOs/envelopes/random and evaluate the modulation matrix against the dry peak.
7. Cache lane parameters, fold in modulation destinations, push them to `FragmentEngine`.
8. `ShaperEngine::beginBlock`, then per 32-sample chunk: evaluate the shaper (global or per lane
   according to the routing mode), compute the warp frame(s), accumulate the pre-granular source
   offset when needed, render the fragment chunk.
9. `ShaperEngine::endBlock`.
10. `SpectralEngine::process` on the wet buffer when enabled.
11. `DestroyEngine::process` on the wet buffer (damage plus destroy modulation).
12. Width (mid/side), smoothed mix (plus grain-mix modulation) and output gain, write to the output.
13. Push the mono output into the analysis ring. The dry signal used by the mix is delayed by the
    spectral latency when the stage is enabled.

State save (`getStateInformation`) writes the APVTS tree, a `SHAPER` child with one `LANE` tree per
curve, a `PATTERNS` child containing the 16 slot snapshots, and an `AB` child with the two A/B state
trees plus the active slot index. Restore replaces the parameter state, feeds each curve back
through `fromValueTree`, restores the bank, and reloads the A/B slots. Unknown nodes are ignored by
the APVTS, so this is forward-compatible.

---

## 10. UI

- `DislocateLookAndFeel` draws rotary controls, buttons and combo boxes in the industrial palette.
- `ParamKnob` / `ParamToggle` / `ParamCombo` wrap APVTS attachments and support `setParam()` so the
  overview's lane detail row can rebind to the selected lane without rebuilding components.
- `CurveEditor` samples the curve once per pixel for drawing, separates pointer hit-testing from
  the visual line, supports add (click), move (drag), delete (right-click), optional grid snapping
  and per-segment interpolation (set by the STEP action).
- `ModMatrixComponent` maps drag position to bipolar depth, writes through the parameter's
  `setValueNotifyingHost`, and paints each cell as a centre-anchored bar so positive/negative
  routing reads at a glance.
- `WaveformDisplay` reads the published peak bins, draws lane position markers and the shaper
  phase cursor.
- `SpectrumDisplay` runs a 2048-point FFT on the analysis ring with a log frequency axis.
- The Spectral page adds the STFT controls, a live latency readout and a signal-chain strip that
  highlights the STFT's position between Fragment and Destroy.
- `PresetBar` combines the factory/user preset browser, save dialog, preset folder menu and the A/B
  controls; it listens to processor change messages to keep the A/B label in sync.
- `ShaperPage` owns the 64-step curve undo/redo stacks, exposes `undoEdit()` / `redoEdit()` for
  `Ctrl+Z` / `Ctrl+Shift+Z`, and refreshes itself on processor change messages (preset or A/B load).
- Pages are plain components hosted by `PluginEditor`, which owns the tabs, header, footer and
  keyboard shortcuts.

All UI parameter writes go through APVTS, so every control is already host-automatable and visible
to the DAW's generic editor.

---

## 11. Performance notes

- Worst case granular cost: 8 lanes x 10 grains = 80 interpolated stereo reads per sample, plus
  eight filters. At 48 kHz that is ~7.7 M reads/s, comfortably within one core on a modern CPU.
- Curve evaluation is at most five lookups per 32-sample chunk (volume/pan are per sample but only
  two curves), and the try-lock snapshot makes edit contention effectively free.
- The ring is 32 s stereo float: ~12.3 MB at 48 kHz, ~49 MB at 192 kHz. Import adds one pending
  buffer of the same size.
- Scope updates are strided (512 bins x 6 taps) every 100 ms, not a full buffer scan.
- The spectral stage adds two 1024-point complex FFTs per 256-sample hop (~750 FFTs/s) and, when
  frequency shift is active, a 255-tap FIR per channel. Expect a few percent of one core on a
  modern desktop; the stage is skipped entirely when `SPECTRAL ON` is off.

---

## 12. Where the next milestones plug in

**Shipped in V1.0**
- 8-lane granular core with per-lane filters, direction, randomisation and drift.
- Shaper routing: Pre-Granular scrub, Per-Fragment phase offset, Post-Granular and Global.
- Modulation: 6 sources x 8 destinations with a click-and-drag matrix.
- Persistent 16-slot pattern bank.
- STFT spectral stage: freeze, bin shift, blur and Hilbert frequency shift with fixed latency and
  dry-path compensation.
- Factory preset browser (10 presets), user presets in Documents, A/B compare and curve undo/redo.
- Windows installer targeting `C:\Program Files\Common Files\VST3`.

**Out of scope for this milestone**
- macOS packaging (`.pkg` / notarisation) - the code is portable but no macOS artefacts are built.
- CI/pluginval pipeline and in-app pattern preset library.

---

## 13. Parameter IDs

IDs are stable strings defined once in `Source/Parameters.h` and referenced by the processor and
UI. Groups:

```
global.*      mix, output, width, chaos, instability, damage
buffer.*      freeze, length, mode
shaper.*      enabled, rate, position, timeDepth, pitchDepth, volumeDepth, panDepth, grainDepth
f{0..7}.*     position, size, density, rate, pitch, fine, direction, scan, pan, wander,
              filterType, filterFreq, grainSize, jitter, spread, volume, mute, solo
destroy.*     crush, srr, ringMod, ringFreq, tone, drive, feedback, delayTime, delayMix, diffusion
spectral.*    enabled, freeze, shift, blur, freqShift
mod.*         lfo1Rate, lfo1Depth, lfo1Shape, lfo2Rate, lfo2Depth, lfo2Shape
mod.mS.DEPTH  S = 0..5 source, DEPTH = lanePos | grain | pitch | pan | filter | time |
              grainMix | destroy   (48 bipolar depth parameters)
```

Changing an ID breaks saved sessions; add new parameters instead of renaming existing ones.

The plugin state also carries two non-parameter nodes:

```
SHAPER        one LANE tree per shaper curve
PATTERNS      16 SLOT trees, each with five LANE trees
AB            SLOT A / SLOT B state trees + active index
```

These are appended by `getStateInformation` and restored in `setStateInformation`; the APVTS
ignores unknown nodes, so hosts and future versions stay compatible.

---

## 14. Packaging and installer

`scripts/package.ps1` builds the Release artefacts and compiles `installer/DISLOCATE.iss` with
Inno Setup 6.

```
[Files]
VST3 bundle   -> {commonpf}\Common Files\VST3\DISLOCATE.vst3
Standalone    -> {autopf}\ACNA Audio\DISLOCATE\DISLOCATE.exe
```

Key installer properties:

- `PrivilegesRequired=admin` (Program Files), `ArchitecturesInstallIn64BitMode=x64compatible`.
- The VST3 path is fixed and independent of the standalone install directory, so DAWs scan the
  standard shared folder.
- `[UninstallDelete]` removes the VST3 bundle directory.
- `Vst3Folder` and `PrivilegesLevel` are preprocessor defines guarded by `#ifndef`; a CI job (or
  the verification flow used during development) can compile the same script with
  `/DVst3Folder={tmp}\... /DPrivilegesLevel=lowest`, install silently, assert the bundle layout,
  and uninstall without elevation.

`scripts/package.ps1` also writes `dist\DISLOCATE-<version>-portable.zip` as a fallback for
machines that cannot run installers, and `scripts/install-vst3.ps1` offers a direct elevated copy
for developers.

---

## 15. Presets, A/B and undo

### State capture

`captureState()` builds the canonical preset payload: the APVTS state tree, the five shaper curves
under `SHAPER`, and the 16 pattern snapshots under `PATTERNS`. `restoreState()` feeds that back
through `state.replaceState`, `Curve::fromValueTree` and `PatternBank::fromValueTree`, then sends a
change message so UI components repaint even when the change did not come from a control gesture.

`captureState()` deliberately excludes the A/B slots, which prevents recursive growth.

### Factory presets

`Presets.cpp` returns a static list of `Preset` definitions: a name, category, parameter override
list and optional five-lane curve set. `DislocateAudioProcessor::applyPreset`:

1. resets every parameter to `getDefaultValue()` (so presets are independent of prior state);
2. applies the overrides with `convertTo0to1` + `setValueNotifyingHost` (host automation and undo
   gestures stay coherent);
3. writes each curve with `Curve::setPoints`, or a flat default if the lane is unspecified;
4. broadcasts the change.

The current factory set covers Init, Tape Stop, Stutter Grid, Reverse Clouds, Granular Halo,
Half-Time Drift, Broken Transmission, Spectral Ruin, Dub Chamber and Empty Signal.

### User presets

`PresetBar` writes `captureState().createXml()` to
`Documents\ACNA Audio\DISLOCATE\Presets\<name>.dislocate` and loads with `XmlDocument` +
`ValueTree::fromXml` + `restoreState`. The browser groups factory and user entries with combo
section headings and supports previous/next, save, refresh, reveal folder, delete and reset.

### A/B

Two `ValueTree` slots hold full captures. Toggling captures the current state into the active slot
and restores the other; the first toggle copies the current state into both so B starts identical
to A. Copy writes the current capture into the inactive slot. Both slots and the active index are
persisted in the `AB` node of the plugin state.

### Curve undo

`ShaperPage` keeps `CurveSnapshot = array<vector<CurvePoint>, 5>` stacks (64 entries). A snapshot is
pushed from `CurveEditor::onEditStart` before a drag/add/remove and before randomise, invert,
mirror, step, clear and pattern recall. Undo moves the current state to the redo stack and restores
the previous snapshot; redo is symmetric. Preset and A/B loads clear both stacks because they
replace the whole model. Shortcuts are `Ctrl+Z`, `Ctrl+Shift+Z` and `Ctrl+Y`.
