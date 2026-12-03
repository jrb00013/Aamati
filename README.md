# Aamati

**Music intelligence stack** — groove-aware mood models, an ONNX-backed JUCE plugin that reacts in real time, and an AI critic that scores mixes and can drive reward / RLAIF fine-tunes.

Not a toy MIDI synth. Aamati closes the loop from **MIDI → features → trained models → live DSP → human-grade critique**, and plugs into [Deepiri Calliope](https://github.com/Team-Deepiri/deepiri-calliope) as shared mood vocabulary for remaster / analysis pipelines.

## What it does

| Layer | Capability |
|-------|------------|
| **Groove ML** | Extract rhythmic / harmonic groove features from MIDI; train a family of classifiers (energy, swing, fill activity, density, FX character, timing feel, …) plus a main 10-class mood model; export **ONNX** for the plugin |
| **Mood space** | Chill · Energetic · Suspenseful · Uplifting · Ominous · Romantic · Gritty · Dreamy · Frantic · Focused — mapped to tempo, density, and energy envelopes |
| **Realtime plugin** | JUCE VST/AU/standalone: buffer-rate feature extraction, ONNX mood inference, mood-conditioned processing, mid/side, EQ, groove shaping |
| **Pitch & expression** | YIN tracker, STFT / granular pitch tools, pitch corrector, emotional optimizer — performance DSP, not just labels |
| **AI critic** | Pairwise song compare: mix-quality score, emotional “feel,” multi-provider LLM critique; reward-model + RLAIF labeling paths for preference learning |
| **Deepiri bridge** | Calliope loads Aamati mood mappings so remaster / analyze APIs stay on the same categorical vocabulary |

## Architecture (short)

```
MIDI / audio
    │
    ├─► aamati_ml ── feature extract → train → .joblib + groove_mood_model.onnx
    │                                              │
    └─► JUCE plugin ◄──── ONNX Runtime ◄───────────┘
              │
              ├─ mood-conditioned FX / groove / pitch
              └─ Critic panel ──► mix scorer + LLM providers
```

Python owns training, labeling, and critique. C++ owns latency-sensitive inference and DSP. Models move across the boundary as ONNX + a manifest.

## Quick start

```bash
./setup.sh          # submodules + Python deps + CMake configure/build
./setup.sh --run    # same, then launch the Standalone app
```

System packages and CMake notes: [docs/COMMANDS.md](docs/COMMANDS.md#quick-start-one-command).

**Python-only (no plugin build):**

```bash
python3 scripts/setup_aamati.py
python3 scripts/run_aamati.py --interactive    # train
python3 scripts/test_aamati.py                 # suite
```

**Preview mood on one MIDI** (no ONNX/torch/plugin required — same offline heuristic used when models aren’t loaded):

```bash
python3 -m aamati_ml.preview_mood path/to/file.mid
```

**AI critic (CLI):**

```bash
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav
```

**Agentic MCP (optional — local stdio + voice):**

```bash
pip install -r requirements-mcp.txt   # or: python3 scripts/setup_aamati.py --mcp
python -m aamati_ml.mcp.server
```

See [docs/MCP.md](docs/MCP.md) for Cursor `mcpServers` config and tool list.

## ML workflow

```bash
# Features
python3 aamati_ml/main.py --mode extract --interactive

# Train (all or groups)
python3 aamati_ml/main.py --mode train
python3 aamati_ml/scripts/train_models.py --models basic advanced

# Predict / automate / status
python3 aamati_ml/main.py --mode predict
python3 aamati_ml/main.py --mode automate --workflow training
python3 aamati_ml/main.py --mode status
```

Trained artifacts land under `aamati_ml/` and ship into the plugin via `Resources/` (see `models_manifest.json`).

### Mood categories

| Mood | Feel | Tempo | Density | Energy |
|------|------|-------|---------|--------|
| Chill | Loose, minimal, mellow | 60–115 | 2–10 | 2–5 |
| Energetic | Tight, aggressive, driving | 120–175 | 20–40 | 13–15 |
| Suspenseful | Tense, minor, stabs | 75–125 | 6–18 | 6–9 |
| Uplifting | Bright, major | 100–160 | 10–26 | 7–13 |
| Ominous | Brooding, dark, sparse | 55–100 | 4–12 | 5–8 |
| Romantic | Flowing, warm | 60–125 | 10–20 | 5–9 |
| Gritty | Dirty, mechanical, raw | 135–180 | 15–33 | 10–14 |
| Dreamy | Washed, reverb-forward | 70–110 | 5–15 | 5–8 |
| Frantic | Chaotic, rapid | 160–250 | 22–40 | 14–17 |
| Focused | Steady, precise | 83–135 | 8–22 | 8–11 |

## Plugin surface

- **Live ML** — model status, predicted mood, sensitivity (0.1×–2.0×), enable toggle  
- **Tone** — HPF 20 Hz–5 kHz, LPF 5–22 kHz, mid/side  
- **Critic panel** — pick two clips → mix score + feel label + LLM critique ([docs/COMMANDS.md](docs/COMMANDS.md#in-the-plugin-ui))

Build-only: `python3 scripts/run_aamati.py --build-only` (or CMake via COMMANDS.md).

## Calliope / Deepiri

Set `AAMATI_ROOT` to your `aamati_ml` tree for local bridge work. Calliope’s `AamatiBridge` imports `mood_mappings` when present so `/v1/music/analyze` and remaster prompts share labels with this repo. Details: [docs/CALLIOPE_INTEGRATION.md](docs/CALLIOPE_INTEGRATION.md).

## Docs

| Doc | Contents |
|-----|----------|
| [docs/COMMANDS.md](docs/COMMANDS.md) | Build, install, run |
| [docs/JUCE_PLUGIN_SETUP.md](docs/JUCE_PLUGIN_SETUP.md) | Plugin setup |
| [docs/COMPLETE_USAGE_GUIDE.md](docs/COMPLETE_USAGE_GUIDE.md) | End-to-end usage |
| [docs/TRAINING_GUIDE.md](docs/TRAINING_GUIDE.md) | Training |
| [docs/INTEGRATION_TESTING_GUIDE.md](docs/INTEGRATION_TESTING_GUIDE.md) | Integration tests |
| [aamati_ml/README.md](aamati_ml/README.md) | ML package internals |

## Stack

- **C++** — JUCE plugin, ONNX Runtime inference, realtime DSP  
- **Python** — feature extraction, scikit-learn / PyTorch training paths, critic, RLAIF / reward models  
- **Formats** — MIDI in, ONNX models out, WAV for critic compares  

## License

MIT — see [LICENSE](LICENSE).

## Acknowledgments

JUCE · ONNX Runtime · Pretty MIDI · scikit-learn · Team Deepiri (Calliope bridge)
