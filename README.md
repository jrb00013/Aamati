#  Aamati - AI-Powered Music Mood Analysis & Processing

Aamati is a comprehensive system that combines machine learning with real-time audio processing to analyze musical mood and apply intelligent effects. It consists of a Python-based ML training pipeline and a JUCE-based audio plugin for real-time processing.


Project automation scripts live in `scripts/`. Long-form guides are in `docs/` (see [docs/COMMANDS.md](docs/COMMANDS.md) for build, install, and run commands).

## Start

### 0. One-command setup (recommended)
```bash
./setup.sh          # submodules + Python deps + CMake configure/build
./setup.sh --run    # same, then launch the built Standalone app
```
See [docs/COMMANDS.md](docs/COMMANDS.md#quick-start-one-command) for the
system packages CMake needs first, and what to do if it can't find `cmake`.

### 1. Complete Setup (Python only, no plugin build)
```bash
# Run the comprehensive setup script (from repository root)
python3 scripts/setup_aamati.py

# This will:
# - Install all Python dependencies (including the AI-critic feature's deps)
# - Setup ONNX Runtime
# - Organize the ML structure
# - Create build scripts
# - Setup Resources directory
```

### 2. Train ML Models
```bash
# Interactive training (recommended for first time)
python3 scripts/run_aamati.py --interactive

# Non-interactive training (for automation)
python3 scripts/run_aamati.py --non-interactive
```

### 3. Build JUCE Plugin
```bash
# Or use the one-command setup above, or drive CMake directly:
# see docs/COMMANDS.md for the full cmake configure/build commands
python3 scripts/run_aamati.py --build-only
```

### 4. Test Everything
```bash
# Run comprehensive test suite
python3 scripts/test_aamati.py

# Run specific tests
python3 scripts/test_aamati.py --test ml
python3 scripts/test_aamati.py --test juc
```

## ML System Usage

### Feature Extraction
```bash
# Extract features from MIDI files
python3 aamati_ml/main.py --mode extract --interactive

# Non-interactive mode
python3 aamati_ml/main.py --mode extract --non-interactive
```

### Model Training
```bash
# Train all models
python3 aamati_ml/main.py --mode train

# Train specific model groups
python3 aamati_ml/scripts/train_models.py --models basic advanced
```

### Predictions
```bash
# Generate mood predictions
python3 aamati_ml/main.py --mode predict
```

### Preview a MIDI
```bash
# Label one MIDI file without training models or building the plugin
python3 -m aamati_ml.preview_mood path/to/file.mid
```
Prints JSON with the groove features used, a mood from the 10 categories, and a short reason. It parses the MIDI file in pure Python and applies the same offline heuristic the training pipeline uses when no trained model is loaded, so it does not need ONNX, torch, or a plugin build.

### Song Comparison / AI Critic
```bash
# Compare songs and get a mix-quality score + LLM critique
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav

# See docs/COMMANDS.md for the manual reward-model / fine-tune workflow
```

### Automation
```bash
# Run complete training workflow
python3 aamati_ml/main.py --mode automate --workflow training

# Run data management
python3 aamati_ml/main.py --mode automate --workflow data-management

# Check system status
python3 aamati_ml/main.py --mode status
```

## JUCE Plugin Features

### Audio Processing
- **Real-time feature extraction**: Analyzes audio in real-time
- **Mood prediction**: Uses trained ML models to predict musical mood
- **Dynamic processing**: Applies different effects based on predicted mood
- **Traditional EQ**: High-pass and low-pass filters
- **Mid/Side processing**: Stereo image manipulation

### ML Integration
- **10 mood categories**: Chill, energetic, suspenseful, uplifting, ominous, romantic, gritty, dreamy, frantic, focused
- **Real-time analysis**: Processes audio every buffer
- **Configurable sensitivity**: User can control ML processing intensity
- **Live status display**: Shows model status and predictions

### UI Controls
- **High Pass Frequency**: 20Hz - 5kHz
- **Low Pass Frequency**: 5kHz - 22kHz
- **ML Sensitivity**: 0.1x - 2.0x
- **ML Enabled**: Toggle for ML processing
- **Live Status**: Model status, predicted mood, feature extraction status
- **AI Music Critic panel**: pick two songs and get a mix-quality score, an
  emotional "feel" label, and an LLM critique on which sounds better — see
  [docs/COMMANDS.md](docs/COMMANDS.md#in-the-plugin-ui)

## Development

### Adding New Features
1. **ML Features**: Update `src/core/feature_extractor.py`
2. **Mood Processing**: Update `Source/PluginProcessor.cpp`
3. **UI Controls**: Update `Source/PluginEditor.cpp`
4. **Models**: Add new training scripts in `src/models/`

### Model Updates
1. Retrain models using Python scripts
2. Export to ONNX format
3. Update model loading code if needed
4. Test with the plugin

### Testing
```bash
# Run all tests
python3 scripts/test_aamati.py

# Run specific test categories
python3 scripts/test_aamati.py --test python
python3 scripts/test_aamati.py --test ml
python3 scripts/test_aamati.py --test juc
```

## 📊 ML Models

The system uses multiple ML models:

1. **Main Mood Model** (`groove_mood_model.onnx`): Predicts overall mood
2. **Feature Classification Models**:
   - Energy classification
   - Dynamic intensity
   - Swing detection
   - Fill activity
   - Rhythmic density
   - FX character
   - Timing feel

## 🎵 Mood Categories

| Mood | Characteristics | Tempo | Density | Energy |
|------|----------------|-------|---------|--------|
| 🧊 Chill | Loose, minimal, mellow | 60-115 | 2-10 | 2-5 |
| ⚡ Energetic | Tight, aggressive, driving | 120-175 | 20-40 | 13-15 |
| 🕳️ Suspenseful | Tense, minor scales, stabs | 75-125 | 6-18 | 6-9 |
| 🌅 Uplifting | Bright, major harmonies | 100-160 | 10-26 | 7-13 |
| 🌑 Ominous | Brooding, dark, sparse | 55-100 | 4-12 | 5-8 |
| 💘 Romantic | Flowing, expressive, warm | 60-125 | 10-20 | 5-9 |
| 🪓 Gritty | Dirty, mechanical, raw | 135-180 | 15-33 | 10-14 |
| 💭 Dreamy | Reverb-heavy, washed | 70-110 | 5-15 | 5-8 |
| 🌀 Frantic | Chaotic, rapid, wild | 160-250 | 22-40 | 14-17 |
| 🎯 Focused | Steady, repetitive, precise | 83-135 | 8-22 | 8-11 |

## Troubleshooting

### Common Issues

1. **Models not loading**: Check if models exist in `Resources/` folder
2. **Build failures**: Ensure JUCE and ONNX Runtime are properly installed
3. **Import errors**: Run `python3 scripts/setup_aamati.py` to install dependencies
4. **Plugin not working**: Check console output for error messages

### Debug Mode
```bash
# Enable verbose output (test runner)
python3 scripts/test_aamati.py --verbose
```

### Logs
Check logs in `aamati_ml/logs/` for detailed information about ML operations.

## Documentation

- **Commands (build, install, start)**: [docs/COMMANDS.md](docs/COMMANDS.md)
- **Setup Guide**: [docs/JUCE_PLUGIN_SETUP.md](docs/JUCE_PLUGIN_SETUP.md)
- **Usage / training / integration testing**: [docs/COMPLETE_USAGE_GUIDE.md](docs/COMPLETE_USAGE_GUIDE.md), [docs/TRAINING_GUIDE.md](docs/TRAINING_GUIDE.md), [docs/INTEGRATION_TESTING_GUIDE.md](docs/INTEGRATION_TESTING_GUIDE.md)
- **ML Documentation**: `aamati_ml/README.md`
- **API Reference**: See docstrings in source files

## Contributing

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests
5. Submit a pull request

## 📄 License

This project is licensed under the MIT License - see the LICENSE file for details.

## Acknowledgments

- JUCE framework for audio plugin development
- ONNX Runtime for model inference
- Pretty MIDI for MIDI file processing
- Scikit-learn for machine learning
- All contributors and testers
