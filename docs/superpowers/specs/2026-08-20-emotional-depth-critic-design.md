# Emotional-Depth Critique — Design (Phase 3)

Builds on Phase 1 (mix-quality scorer + critic + judgment log + reward
model) and Phase 2 (multi-provider router). Phase 1/2's critic only ever
judged mix engineering (loudness, clipping, spectral balance, dynamics,
stereo width) — it has no sense of tempo, key, or emotional character. This
phase adds that signal and updates the critic's prompt to discuss feel and
emotional impact alongside mix quality, so the critique reads like it
actually listened for something, not just measured levels.

## Goal

1. Extract tempo (BPM) and musical key/mode (e.g. "C major", "A minor")
   from audio using real signal analysis (`librosa`), not guesswork.
2. Classify a simple emotional-character label from tempo + mode (e.g. fast
   + major → "uplifting/energetic", slow + minor → "somber/melancholic")
   using an explicit, documented heuristic table — not another ML model
   (keeps this phase scoped and testable; a learned emotional classifier is
   a future phase).
3. Feed these features into the existing critic prompt (shared across all
   four providers since Phase 2's fix deduplicated `_SYSTEM_PROMPT`) so the
   critique explicitly addresses emotional impact, not only mix quality.
4. Surface the emotional character label in `compare_songs.py`'s printed
   output.

## Non-goals

- No learned/ML-based emotion classifier — heuristic tempo+mode mapping
  only, explicitly documented as approximate.
- No change to the deterministic `mix_quality_scorer`'s 0-100 score or its
  5 existing sub-scores — emotional character is informational context fed
  to the critic prompt, not a new scored dimension blended into `overall`.
- No change to `judgment_log.py`'s schema beyond the fact that `features`
  dicts now carry additional keys (`tempo_bpm`, `key`, `mode`,
  `mode_confidence`) — existing consumers (`reward_model.py`,
  `rl_finetune.py`) already treat `features` as an open dict and are
  unaffected (reward_model.py's `_vectorize` only reads its fixed 8-key
  list, ignoring extras).

## Architecture

```
audio_features.extract_audio_features(path)  ─┐
                                                ├─► merged features dict ─► mix_quality_scorer.score() (unchanged, uses its 8 keys)
emotional_features.extract_emotional_features(path) ─┘        │
                                                                ├─► emotional_scorer.classify_emotional_character(tempo, mode)
                                                                │         │
                                                                ▼         ▼
                                                         critic_router.route_critique(songs)  (prompt now mentions tempo/key/mode)
                                                                │
                                                                ▼
                                                   compare_songs.py prints score + emotional label + critique
```

## Components

- `aamati_ml/src/core/emotional_features.py` — new.
  `extract_emotional_features(path: str) -> dict` returning
  `{"tempo_bpm": float, "key": str, "mode": str, "mode_confidence": float}`.
  Uses `librosa.beat.beat_track` for tempo and a Krumhansl-Schmuckler
  key-profile correlation against `librosa.feature.chroma_cqt` for key/mode
  (`mode` is `"major"` or `"minor"`, `mode_confidence` is the normalized
  correlation strength of the winning profile, 0.0-1.0).
- `aamati_ml/src/core/emotional_scorer.py` — new.
  `classify_emotional_character(tempo_bpm: float, mode: str) -> dict`
  returning `{"label": str, "descriptor": str}` from an explicit lookup
  table crossing tempo bands (slow <90 BPM, medium 90-140, fast >140)
  with mode (major/minor) — 6 combinations, each with a short label and a
  one-sentence descriptor.
- `aamati_ml/src/core/llm_critic.py` — modify `_SYSTEM_PROMPT` (the single
  shared prompt constant, per Phase 2's dedup fix) to explicitly ask the
  critic to address "emotional character and feel" using the `tempo_bpm`,
  `key`, `mode`, and any `emotional_character` fields present in each
  song's features, alongside the existing mix-quality framing.
- `aamati_ml/compare_songs.py` — modify: after extracting audio features,
  also call `extract_emotional_features` and
  `classify_emotional_character`, merge the results into each song's
  `features` dict (so they flow into the existing critic payload
  unchanged) and into the printed CLI output.

## Error handling

- `extract_emotional_features` degrades gracefully: if `librosa` analysis
  fails on a very short/silent/corrupt file, return
  `{"tempo_bpm": 0.0, "key": "unknown", "mode": "unknown", "mode_confidence": 0.0}`
  rather than raising — `compare_songs.py` must not crash a whole
  comparison because one song's tempo/key couldn't be estimated.
- `classify_emotional_character` handles `mode="unknown"` by returning a
  neutral `{"label": "indeterminate", "descriptor": "Emotional character could not be determined."}`.

## Testing

- `emotional_features.py`: tested against synthetic audio (a clear 120 BPM
  click track / sine-tone pattern) generated in-test via `numpy`/`soundfile`
  — no binary fixtures committed, consistent with Phase 1's testing
  approach. Assert tempo is within a reasonable tolerance band (real tempo
  estimation isn't exact) and that a corrupt/silent input degrades to the
  fallback dict rather than raising.
- `emotional_scorer.py`: pure function, exhaustively tested against all 6
  tempo-band × mode combinations plus the `"unknown"` mode fallback.
- `compare_songs.py`: existing mocked tests extended to confirm emotional
  features are merged into the features dict passed to the critic.

## New dependencies

Re-add `librosa` to `requirements.txt` (it was removed in Phase 1's final
review as unused — it is now genuinely used for tempo/key extraction).
