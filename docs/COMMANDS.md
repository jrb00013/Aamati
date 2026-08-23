# Build, install, and run

Run these from the **repository root** (`Aamati/`) unless noted.

## Quick start (one command)

```bash
./setup.sh          # submodules, Python deps, CMake configure + build
./setup.sh --run    # same, then launch the built Standalone app
```

This pulls/updates git submodules (JUCE, onnxruntime, midifile), installs all
Python dependencies (from `requirements.txt`, including the AI-critic
feature's deps), configures CMake, and builds the plugin + Standalone + Studio
targets. See "Linux system packages" below for the system libraries CMake
needs before this can succeed.

## Quick start (Python only)

```bash
python3 scripts/setup_aamati.py
python3 scripts/run_aamati.py --full-pipeline
```

Same flow as `startAamati.sh` — skips the JUCE/CMake build entirely.

## Python dependencies

```bash
pip3 install pandas numpy scikit-learn joblib torch skl2onnx
```

### ONNX Runtime (manual install example, Linux x64)

```bash
cd ~/Downloads
wget https://github.com/microsoft/onnxruntime/releases/download/v1.17.0/onnxruntime-linux-x64-1.17.0.tgz
tar -xzf onnxruntime-linux-x64-1.17.0.tgz
sudo mv onnxruntime-linux-x64-1.17.0 /opt/onnxruntime
```

## Linux system packages (JUCE / plugin build)

```bash
sudo apt update
sudo apt install -y \
    build-essential \
    cmake \
    ninja-build \
    libasound2-dev \
    libjack-jackd2-dev \
    libx11-dev \
    libxrandr-dev \
    libxinerama-dev \
    libxcursor-dev \
    libfreetype6-dev \
    libcurl4-openssl-dev \
    libgtk-3-dev \
    pkg-config \
    git \
    unzip
```

## CMake configure and build

### With Ninja

```bash
rm -rf build
cmake -B build -S . -G Ninja \
  -DJUCE_APPLICATION_NAME="Aamati" \
  -DJUCE_ENABLE_MODULE_SOURCE_GROUPS=ON \
  -DJUCE_BUILD_VST3_PLUGIN=ON \
  -DJUCE_BUILD_PLUGIN_STANDALONE=ON
ninja -C build
```

Optional Windows toolchain (adjust path to your checkout):

```bash
cmake -B build -S . -G Ninja \
  -DJUCE_APPLICATION_NAME="Aamati" \
  -DJUCE_ENABLE_MODULE_SOURCE_GROUPS=ON \
  -DJUCE_BUILD_VST3_PLUGIN=ON \
  -DJUCE_BUILD_PLUGIN_STANDALONE=ON \
  -DCMAKE_TOOLCHAIN_FILE=../CMake/toolchains/Toolchain-VS2022.cmake
```

### Without Ninja

```bash
rm -rf build
cmake -B build -S . \
  -DJUCE_APPLICATION_NAME="Aamati" \
  -DJUCE_ENABLE_MODULE_SOURCE_GROUPS=ON \
  -DJUCE_BUILD_VST3_PLUGIN=ON \
  -DJUCE_BUILD_PLUGIN_STANDALONE=ON \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build --config Release
```

## Run standalone build output

```bash
./build/Aamati_artefacts/Standalone/Aamati
```

(Exact artefact path may differ by OS and generator.)

## Python environment (`aamati_ml`)

```bash
cd aamati_ml
python3 -m venv venv
source venv/bin/activate   # Windows: venv\Scripts\activate
pip install pretty_midi
# ... install other deps as needed ...
deactivate
```

## Song Comparison / AI Critic

Compare two or more songs and get a mix-quality score plus an LLM critique:

```bash
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav
```

Set `ANTHROPIC_API_KEY` to enable the LLM critique; without it, ranking
falls back to the deterministic mix-quality score only. Every comparison is
logged to `data/judgments.jsonl`.

By default, Aamati tries a local Ollama model first, then falls back to
Claude if Ollama is unavailable. Override the order (or add OpenAI/Gemini)
with:

```bash
# One-off override
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav --provider claude,openai

# Persistent override
export AAMATI_CRITIC_PROVIDERS=ollama,claude,openai,gemini
```

Relevant environment variables per provider:
- `OLLAMA_BASE_URL` (default `http://localhost:11434`), `OLLAMA_MODEL` (default `llama3.1`)
- `ANTHROPIC_API_KEY` (Claude)
- `OPENAI_API_KEY` (OpenAI)
- `GOOGLE_API_KEY` (Gemini)

Every provider degrades gracefully if its server/SDK/key is unavailable —
comparison always falls back to the deterministic mix-quality score if no
configured provider succeeds.

Since Phase 3, the critic also receives tempo, key, mode, and a heuristic
emotional-character label (e.g. "uplifting/energetic", "somber/melancholic")
alongside mix-quality features, and is prompted to weigh emotional feel
together with mix quality rather than judging levels alone. The CLI prints
this label under each song's score breakdown.

Once you've logged at least 20 comparisons, you can manually fine-tune a
local critic model on that preference data:

```bash
python3 -m aamati_ml.src.models.rl_finetune \
    --log-path data/judgments.jsonl \
    --base-model <huggingface-model-id> \
    --output-dir aamati_ml/models/trained/critic_dpo
```

This is a manual, explicit step — it is never triggered automatically.

## RLAIF mood auto-labeling (original pipeline → analysis)

Every `compare_songs` run (and non-interactive training) auto-labels each
track into Aamati's 10 mood classes using RLAIF:

1. **Learned student** — `aamati_ml/models/trained/mood_label_model.joblib`
   if present and confident
2. **AI teacher** — same provider order as the critic (`ollama` → `claude`, …)
3. **Heuristic fallback** — original groove-pipeline tempo/density/energy rules

Labels append to `data/mood_labels.jsonl`. MIDI inputs reuse the original
groove `FeatureExtractor` so analysis feels like the music AI bot processing
a track, not only a mix meter.

Retrain the student model once you have ≥20 labels:

```bash
python3 -m aamati_ml.src.models.mood_label_model \
    --log-path data/mood_labels.jsonl \
    --output aamati_ml/models/trained/mood_label_model.joblib
```

Non-interactive training also uses RLAIF instead of the old heuristic-only
assigner:

```bash
python3 aamati_ml/src/core/training_pipeline.py --non-interactive
```

### In the plugin UI

The Aamati plugin/Standalone has an **"AI Music Critic"** panel (left nav,
alongside the other feature buttons) that wraps `compare_songs.py`: choose
two songs, click Compare, and watch a live analysis visualization (waveform
scan + pipeline stages: Ingest → Extract → RLAIF mood → Mix score → AI
critic) while the score/feel/mood/critique fill in. It shells out to
`python3 aamati_ml/compare_songs.py --json` under the hood, so `python3`
must be on `PATH` and the Python deps above must be installed (`./setup.sh`
handles both). If the plugin can't find
`aamati_ml/compare_songs.py` (e.g. a plugin installed outside the repo
checkout), set the `AAMATI_ROOT` environment variable to your Aamati repo
path before launching the plugin/Standalone.

---

Legacy notes were merged from `CommandForStarting.txt` and `install_commands.txt`. Prefer the paths above for new setups.
