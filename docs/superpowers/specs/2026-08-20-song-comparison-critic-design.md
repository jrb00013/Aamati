# Song Comparison / AI Critic — Design

## Goal

Given two or more songs (WAV/MP3 audio and/or MIDI files), Aamati picks the
best-sounding one and explains why — combining an objective mix-quality score
with a natural-language LLM critique, and logging every judgment as training
data for a reward model that will eventually let a small local model stand in
for the LLM call.

## Scope for this change

1. Audio feature extraction (WAV/MP3): loudness (integrated LUFS), true-peak /
   clipping ratio, spectral balance (low/mid/high band energy ratios), dynamic
   range (crest factor), stereo width/correlation.
2. MIDI feature extraction: out of scope for `compare_songs.py` v1. The
   existing `aamati_ml/src/core/feature_extractor.py` mood/groove pipeline
   outputs a fundamentally different feature schema (mood/groove labels, not
   mix-quality metrics) and stays reachable via its own existing entrypoints
   (`aamati_ml/main.py --mode predict`). Folding MIDI into `compare_songs.py`
   is a fast-follow once a mood-based scoring path is designed — not silently
   promised here.
3. Deterministic **mix-quality scorer**: a documented, unit-testable function
   mapping extracted features → a 0-100 score + per-metric breakdown. This is
   the fallback ranking when the LLM call is unavailable/fails.
4. **LLM critic**: sends the *extracted features* (never raw audio) for all
   input songs to the Claude API, gets back a written critique per song plus a
   pairwise/overall preference ranking. Failures fall back to the deterministic
   score with a note that the LLM step was skipped.
5. **Judgment log**: every comparison (features in, LLM verdict out) is
   appended to a local JSONL dataset — this is the preference data the reward
   model trains on. No comparison ever blocks on this succeeding.
6. **Reward model**: a small regressor (scikit-learn, consistent with the rest
   of `aamati_ml`) trained on logged (features, preferred-song) pairs, learning
   to score a song's features the way the LLM critic scored it.
7. **RL fine-tune loop**: DPO training of a small local causal LM (e.g. a
   distilled instruct model) using the judgment log as preference pairs, via
   `trl`. This is a *runnable* training script, not a one-shot magic result —
   quality depends on accumulated log size. Retraining is triggered manually
   (`--mode finetune`), never automatically.
8. **CLI**: `python3 aamati_ml/compare_songs.py song_a.wav song_b.mid ...`
   prints per-song scores, the LLM critique, and the winner.

## Non-goals

- No MIDI support in `compare_songs.py` v1 (see item 2 above) — audio files
  (WAV/MP3) only for this pass.
- No changes to the JUCE plugin/Studio UI in this pass — CLI only. Wiring into
  the plugin UI is a follow-up once the CLI is proven out.
- No hosted/automatic retraining pipeline or scheduling — fine-tuning is a
  manual, explicit command.
- No raw audio sent to any external API — only derived numeric features, to
  keep API payloads small and avoid uploading users' unreleased music.

## Architecture

```
songs (wav/mp3/mid)
   │
   ▼
FeatureExtractor (audio_features.py | existing MIDI pipeline)
   │
   ▼
MixQualityScorer (deterministic, always runs) ──► score + breakdown
   │
   ▼
LLMCritic (Claude API call with features only) ──► critique text + verdict
   │                                                     │
   ▼                                                     ▼
CLI output (score, breakdown, critique, winner)   JudgmentLogger → data/judgments.jsonl
                                                          │
                                                          ▼
                                                RewardModel.train() (scikit-learn)
                                                          │
                                                          ▼
                                                RLFineTuner.run() (trl DPO, manual trigger)
```

## Components

- `aamati_ml/src/core/audio_features.py` — `extract_audio_features(path) -> dict`.
  Depends on `librosa`/`soundfile` (new deps). Pure function, unit-testable
  with a couple of synthetic WAV fixtures (silence, clipped sine, normal mix).
- `aamati_ml/src/core/mix_quality_scorer.py` — `score(features: dict) -> ScoreResult`
  (score 0-100 + dict of sub-scores). No network, no ML — pure arithmetic
  thresholds, documented with comments explaining each threshold's source.
- `aamati_ml/src/core/llm_critic.py` — `critique(songs: list[SongFeatures]) -> CriticVerdict`.
  Wraps the `anthropic` SDK (new dep). Times out and falls back gracefully;
  never crashes the CLI if the API key is missing or the call fails.
- `aamati_ml/src/core/judgment_log.py` — append-only JSONL writer/reader,
  `data/judgments.jsonl` (gitignored — user-generated, not committed).
- `aamati_ml/src/models/reward_model.py` — trains/saves a scikit-learn
  regressor from the judgment log, consistent with existing model patterns in
  `aamati_ml/src/models/`.
- `aamati_ml/src/models/rl_finetune.py` — DPO fine-tune script using `trl` +
  `transformers` + `peft` (new deps), reading preference pairs from the
  judgment log. Manual CLI entrypoint, not imported by the comparison path.
- `aamati_ml/compare_songs.py` — top-level CLI: parses file args, dispatches to
  audio or MIDI extraction by extension, runs scorer + critic, prints result,
  appends to judgment log.

## Error handling

- Unsupported/corrupt file → skip that file with a clear error, keep comparing
  the rest.
- Missing `ANTHROPIC_API_KEY` → CLI runs in score-only mode (no critique text),
  clearly labeled, not a crash.
- Reward-model / fine-tune scripts require a minimum judgment-log size (e.g.
  20 logged comparisons) and exit with a clear message if there isn't enough
  data yet — no silently training garbage on 2 data points.

## Testing

- Unit tests for `mix_quality_scorer` (deterministic, no fixtures needed
  beyond hand-built feature dicts).
- Unit tests for `audio_features` against small synthetic WAV fixtures
  generated in the test itself (no binary audio checked into the repo).
- `llm_critic` tested with the Anthropic client mocked — no live API calls in
  CI.
- `rl_finetune.py` is excluded from CI (too heavy); documented as a manual
  script in `docs/COMMANDS.md`.

## New dependencies

Add to `requirements.txt`: `librosa`, `soundfile`, `anthropic`, `transformers`,
`trl`, `peft`. These are heavy — document in README that
`rl_finetune.py`/`llm_critic.py` are optional-extra features, and the core
scorer works without them.
