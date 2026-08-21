# Next steps — Aamati roadmap

Ordered backlog so each layer builds on the last. Pull items into sprints as needed.

---

## 1. Tooling and build (foundation)

- Install and use **CMake** in the dev environment; keep configure/build commands discoverable (see `docs/COMMANDS.md` if present, or root README). `./setup.sh` now automates this end-to-end.
- Add **CI** (e.g. GitHub Actions): configure CMake, build **Aamati** (plugin + Standalone) and **AamatiStudio**, optional smoke step. Extend to a **cross-compilation matrix** (macOS universal Intel/Apple Silicon, Windows) once single-platform CI is green, so VST3/AU artifacts build automatically for distribution.
- Document the **ONNX Runtime** path: local `onnxruntime/` vs downloaded prebuild; call out **Linux x64** vs other platforms. Note: CI (`.github/workflows/ci.yml`) deliberately skips the `onnxruntime/` submodule and always uses the prebuilt `v1.16.3` download (building ORT from source is impractical in CI — 30-60+ min, high RAM), while local dev builds with the submodule present now build the bumped `v1.29.0` from source. That version skew between CI-verified and locally-built binaries should be resolved (e.g. bump `ORT_VERSION` in `CMakeLists.txt` to match, or vice versa) before relying on CI as a full stand-in for a local build.

---

## 2. Plugin stability and quality

- **Listen** on real material: autotune time-domain vs spectral (STFT), automation, and buffer-size changes from the host.
- **Edge cases**: pitch out of YIN range; toggling spectral mid-take (path reset should avoid stale buffers — verify no clicks).
- **Tests** where cheap: `AudioMath` (scale snap, Hz ↔ MIDI); optional offline checks for small DSP helpers.
- **Move ONNX inference off the audio thread.** Confirmed:
  `PluginProcessor.cpp`'s `applyMLProcessing()` calls `modelRunner->predict()`
  synchronously inside `processBlock()`, unthrottled (every buffer), plus a
  `DBG()` call right after — a real dropout risk at small buffer sizes
  (64/128 samples). Fix: run inference on a `juce::Thread`/`juce::ThreadPool`
  job, hand predictions back to the audio thread via a lock-free FIFO
  (`juce::AbstractFifo` or similar), and only re-run inference every N
  buffers rather than every one. Needs a real build + audio device to
  verify — do not attempt blind.
- **Expand DSP driven by existing groove features.** `Rhythmic Density` and
  `Energy` are already tracked; use them to scale a saturation stage for
  "Gritty"/"Energetic" moods, or modulate reverb decay for "Dreamy" — small,
  additive DSP work once the inference-threading fix above lands (don't add
  more audio-thread work on top of the current unthrottled inference call).

---

## 3. Aamati Studio → DAW shell (incremental)

Ship thin vertical slices, not a full DAW in one step.

| Phase | Outcome |
|-------|---------|
| **A** | Transport: play/pause/stop, playhead, time display, seek; can still start from single-file playback. |
| **B** | **Multi-track**: N tracks, per-track level + mute; mix bus; import WAV onto a track at a timeline position. |
| **C** | **Timeline UI**: scroll/zoom, clip regions, rough trim. |
| **D** | **Project file**: JSON (paths, positions, gains); Save / Open. |
| **E** | Audio **device/settings** UI; optional metronome / BPM for grid only (no MIDI recording yet). |

**Defer** (later): MIDI tracks, deep editing, hosting third-party plugins, punch-in recording.

---

## 4. Product integration

- Choose whether **Aamati Studio** shares DSP with the plugin via a **static library** (`PitchCorrector`, feature extractors, etc.) or duplicates code — prefer a **shared module** to avoid drift.
- **ML in Studio**: only if it fits the product story; otherwise keep mood/ML focused on the plugin until Studio is stable.

---

## 5. Documentation and onboarding

- One **getting started** path: clone → submodules → CMake → run Standalone plugin + Studio.
- **Troubleshooting**: missing ONNX, architecture mismatch, empty JUCE submodule (FetchContent fallback).

---

## Suggested priority (2–4 weeks)

1. **Build + CI** — every change is verifiable.
2. **Plugin listen-pass** + small DSP tests.
3. **Studio phases A–B** — transport + multi-track mix + import.
4. **Phases C–D** — timeline + project file — once playback and mixing feel solid.

---

## Related docs

- `docs/COMMANDS.md` — command reference (if maintained).
- `docs/COMPLETE_USAGE_GUIDE.md` — usage.
- `docs/JUCE_PLUGIN_SETUP.md` — JUCE / plugin setup.
