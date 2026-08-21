# Emotional-Depth Critique Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give the critic a sense of tempo, key, and emotional character —
not just mix-engineering metrics — so its critique addresses feel and
emotional impact, and surface that character label in the CLI.

**Architecture:** New `emotional_features.py` extracts tempo/key/mode via
`librosa`; new `emotional_scorer.py` maps tempo+mode to a heuristic
emotional-character label. `compare_songs.py` merges these into each song's
existing `features` dict (already flows unchanged into the critic payload).
`llm_critic.py`'s shared `_SYSTEM_PROMPT` is updated to reference the new
fields explicitly.

**Tech Stack:** `librosa` (tempo/beat tracking, chroma features for key
detection), reusing existing `CriticVerdict`/provider infrastructure from
Phases 1-2 unchanged.

## Global Constraints

- `extract_emotional_features` must never raise — any analysis failure
  (silent/corrupt/too-short audio) degrades to
  `{"tempo_bpm": 0.0, "key": "unknown", "mode": "unknown", "mode_confidence": 0.0}`.
- `classify_emotional_character` must handle `mode="unknown"` with a
  neutral fallback, never raise or return `None`.
- No change to `mix_quality_scorer.score()`'s existing 8-key input schema
  or 5-key breakdown — emotional features are additive context, not a new
  scored dimension.
- No raw audio sent anywhere — same privacy bar as Phases 1-2 (only
  extracted scalars/strings in the features dict).
- Follow existing `aamati_ml/src/core/` conventions (module-level pure
  functions, graceful degradation, synthetic in-test audio fixtures — no
  binary files committed).

---

## File Structure

- `aamati_ml/src/core/emotional_features.py` — new.
  `extract_emotional_features(path: str) -> dict`.
- `aamati_ml/src/core/emotional_scorer.py` — new.
  `classify_emotional_character(tempo_bpm: float, mode: str) -> dict`.
- `aamati_ml/src/core/llm_critic.py` — modify: update `_SYSTEM_PROMPT` text
  only (no signature/behavior changes).
- `aamati_ml/compare_songs.py` — modify: merge emotional features into each
  song's features dict; print the emotional-character label.
- `requirements.txt` — re-add `librosa`.
- Tests: `tests/aamati_ml/test_emotional_features.py`,
  `tests/aamati_ml/test_emotional_scorer.py`; extend
  `tests/aamati_ml/test_compare_songs.py`.

---

### Task 1: Dependencies

**Files:**
- Modify: `requirements.txt`

- [ ] **Step 1: Re-add `librosa`**

Append `librosa` to `requirements.txt` (after the existing `google-generativeai` line from Phase 2).

- [ ] **Step 2: Commit**

```bash
git add requirements.txt
git commit -m "chore: Re-add librosa dependency for tempo/key extraction"
```

---

### Task 2: Emotional character classifier (pure function, no deps)

**Files:**
- Create: `aamati_ml/src/core/emotional_scorer.py`
- Test: `tests/aamati_ml/test_emotional_scorer.py`

**Interfaces:**
- Produces: `classify_emotional_character(tempo_bpm: float, mode: str) -> dict`
  returning `{"label": str, "descriptor": str}`. Consumed by Task 4
  (`compare_songs.py`) and referenced by Task 3's prompt update.

Build this task first (before the `librosa`-dependent Task 3) since it has
zero dependencies and is fully deterministic/testable in isolation.

- [ ] **Step 1: Write failing tests**

```python
# tests/aamati_ml/test_emotional_scorer.py
from aamati_ml.src.core.emotional_scorer import classify_emotional_character


def test_fast_major_is_uplifting():
    result = classify_emotional_character(tempo_bpm=160.0, mode="major")
    assert result["label"] == "uplifting/energetic"


def test_slow_minor_is_somber():
    result = classify_emotional_character(tempo_bpm=70.0, mode="minor")
    assert result["label"] == "somber/melancholic"


def test_medium_major_is_warm():
    result = classify_emotional_character(tempo_bpm=110.0, mode="major")
    assert result["label"] == "warm/content"


def test_medium_minor_is_tense():
    result = classify_emotional_character(tempo_bpm=110.0, mode="minor")
    assert result["label"] == "tense/brooding"


def test_fast_minor_is_intense():
    result = classify_emotional_character(tempo_bpm=170.0, mode="minor")
    assert result["label"] == "intense/frantic"


def test_slow_major_is_reflective():
    result = classify_emotional_character(tempo_bpm=65.0, mode="major")
    assert result["label"] == "reflective/gentle"


def test_unknown_mode_returns_neutral_fallback():
    result = classify_emotional_character(tempo_bpm=120.0, mode="unknown")
    assert result["label"] == "indeterminate"
    assert "could not be determined" in result["descriptor"]


def test_result_always_has_label_and_descriptor_keys():
    for tempo in (50.0, 110.0, 200.0):
        for mode in ("major", "minor", "unknown"):
            result = classify_emotional_character(tempo_bpm=tempo, mode=mode)
            assert set(result.keys()) == {"label", "descriptor"}
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_emotional_scorer.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement `emotional_scorer.py`**

```python
# aamati_ml/src/core/emotional_scorer.py
"""Heuristic emotional-character classification from tempo and mode.

This is an explicit, documented lookup table, not a learned model --
scoped deliberately so it's simple to test and reason about. A future
phase could replace this with a trained classifier if the heuristic
proves too coarse.
"""

_SLOW_MAX_BPM = 90.0
_MEDIUM_MAX_BPM = 140.0

_TABLE = {
    ("slow", "major"): {
        "label": "reflective/gentle",
        "descriptor": "A slow, major-key feel that reads as gentle and reflective rather than sad.",
    },
    ("slow", "minor"): {
        "label": "somber/melancholic",
        "descriptor": "A slow, minor-key feel that leans somber and melancholic.",
    },
    ("medium", "major"): {
        "label": "warm/content",
        "descriptor": "A mid-tempo, major-key feel that reads as warm and content.",
    },
    ("medium", "minor"): {
        "label": "tense/brooding",
        "descriptor": "A mid-tempo, minor-key feel that reads as tense and brooding.",
    },
    ("fast", "major"): {
        "label": "uplifting/energetic",
        "descriptor": "A fast, major-key feel that reads as uplifting and energetic.",
    },
    ("fast", "minor"): {
        "label": "intense/frantic",
        "descriptor": "A fast, minor-key feel that reads as intense and frantic.",
    },
}

_UNKNOWN_RESULT = {
    "label": "indeterminate",
    "descriptor": "Emotional character could not be determined.",
}


def _tempo_band(tempo_bpm: float) -> str:
    if tempo_bpm < _SLOW_MAX_BPM:
        return "slow"
    if tempo_bpm < _MEDIUM_MAX_BPM:
        return "medium"
    return "fast"


def classify_emotional_character(tempo_bpm: float, mode: str) -> dict:
    if mode not in ("major", "minor"):
        return dict(_UNKNOWN_RESULT)
    band = _tempo_band(tempo_bpm)
    return dict(_TABLE[(band, mode)])
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_emotional_scorer.py -v`
Expected: PASS (8 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/emotional_scorer.py tests/aamati_ml/test_emotional_scorer.py
git commit -m "feat(ml): Add heuristic emotional-character classifier from tempo/mode"
```

---

### Task 3: Tempo/key/mode extraction

**Files:**
- Create: `aamati_ml/src/core/emotional_features.py`
- Test: `tests/aamati_ml/test_emotional_features.py`

**Interfaces:**
- Consumes: a filesystem path to a WAV/MP3 file.
- Produces: `extract_emotional_features(path: str) -> dict` returning
  `{"tempo_bpm": float, "key": str, "mode": str, "mode_confidence": float}`.
  Consumed by Task 4 (`compare_songs.py`).

- [ ] **Step 1: Write failing tests using a synthetic click track**

```python
# tests/aamati_ml/test_emotional_features.py
import numpy as np
import soundfile as sf

from aamati_ml.src.core.emotional_features import extract_emotional_features

SR = 22050


def _write_click_track(tmp_path, name, bpm=120.0, duration_s=8.0, sr=SR):
    interval = 60.0 / bpm
    n_samples = int(duration_s * sr)
    audio = np.zeros(n_samples)
    t = 0.0
    while t < duration_s:
        idx = int(t * sr)
        click_len = int(0.01 * sr)
        end = min(idx + click_len, n_samples)
        audio[idx:end] = 0.9
        t += interval
    path = tmp_path / name
    sf.write(str(path), audio, sr)
    return str(path)


def test_extract_returns_all_expected_keys(tmp_path):
    path = _write_click_track(tmp_path, "clicks.wav", bpm=120.0)
    features = extract_emotional_features(path)
    assert set(features.keys()) == {"tempo_bpm", "key", "mode", "mode_confidence"}


def test_tempo_is_in_reasonable_range_for_120bpm_click_track(tmp_path):
    path = _write_click_track(tmp_path, "clicks.wav", bpm=120.0)
    features = extract_emotional_features(path)
    # Tempo estimation on a pure click track can octave-error (60/120/240);
    # assert it lands on a musically-related multiple, not an exact match.
    assert features["tempo_bpm"] > 0.0
    ratio = features["tempo_bpm"] / 120.0
    assert any(abs(ratio - r) < 0.15 for r in (0.5, 1.0, 2.0))


def test_mode_is_major_or_minor_or_unknown(tmp_path):
    path = _write_click_track(tmp_path, "clicks.wav", bpm=100.0)
    features = extract_emotional_features(path)
    assert features["mode"] in ("major", "minor", "unknown")


def test_degrades_gracefully_on_silent_audio(tmp_path):
    silence = np.zeros(SR * 2)
    path = tmp_path / "silence.wav"
    sf.write(str(path), silence, SR)
    features = extract_emotional_features(str(path))
    assert features["tempo_bpm"] >= 0.0
    assert features["mode"] in ("major", "minor", "unknown")


def test_degrades_gracefully_on_missing_file():
    features = extract_emotional_features("/nonexistent/path/does_not_exist.wav")
    assert features == {
        "tempo_bpm": 0.0,
        "key": "unknown",
        "mode": "unknown",
        "mode_confidence": 0.0,
    }
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_emotional_features.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement `emotional_features.py`**

```python
# aamati_ml/src/core/emotional_features.py
"""Tempo and musical key/mode extraction via librosa.

Feeds the LLM critic's prompt with real signal-derived emotional context
(tempo, key, mode) instead of just mix-engineering metrics. Degrades
gracefully to a neutral "unknown" result on any analysis failure -- a
single song's tempo/key estimation failing must never crash a comparison.
"""

import numpy as np

_FALLBACK = {"tempo_bpm": 0.0, "key": "unknown", "mode": "unknown", "mode_confidence": 0.0}

_PITCH_CLASSES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

# Krumhansl-Schmuckler key profiles.
_MAJOR_PROFILE = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
_MINOR_PROFILE = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])


def _estimate_key_and_mode(chroma_mean: np.ndarray):
    best_score = -np.inf
    best_key, best_mode = "C", "major"
    for shift in range(12):
        major_rotated = np.roll(_MAJOR_PROFILE, shift)
        minor_rotated = np.roll(_MINOR_PROFILE, shift)
        major_corr = np.corrcoef(chroma_mean, major_rotated)[0, 1]
        minor_corr = np.corrcoef(chroma_mean, minor_rotated)[0, 1]
        if major_corr > best_score:
            best_score = major_corr
            best_key, best_mode = _PITCH_CLASSES[shift], "major"
        if minor_corr > best_score:
            best_score = minor_corr
            best_key, best_mode = _PITCH_CLASSES[shift], "minor"
    confidence = float(max(0.0, min(1.0, (best_score + 1.0) / 2.0)))
    return best_key, best_mode, confidence


def extract_emotional_features(path: str) -> dict:
    try:
        import librosa

        y, sr = librosa.load(path, sr=None, mono=True)
        if y.size == 0:
            return dict(_FALLBACK)

        tempo, _ = librosa.beat.beat_track(y=y, sr=sr)
        tempo_bpm = float(tempo) if np.isscalar(tempo) else float(tempo[0])

        chroma = librosa.feature.chroma_cqt(y=y, sr=sr)
        chroma_mean = chroma.mean(axis=1)
        if np.allclose(chroma_mean, 0.0):
            return {**_FALLBACK, "tempo_bpm": max(0.0, tempo_bpm)}

        key, mode, confidence = _estimate_key_and_mode(chroma_mean)
        return {
            "tempo_bpm": max(0.0, tempo_bpm),
            "key": key,
            "mode": mode,
            "mode_confidence": confidence,
        }
    except Exception:
        return dict(_FALLBACK)
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_emotional_features.py -v`
Expected: PASS (5 tests). If `test_tempo_is_in_reasonable_range_for_120bpm_click_track`
is flaky due to `librosa` tempo estimation quirks on synthetic clicks, that
is acceptable per the test's own comment about octave errors — the
assertion already tolerates 0.5x/1x/2x multiples; do not loosen it further
without confirming the failure is a genuine tempo-detection miss rather
than an implementation bug.

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/emotional_features.py tests/aamati_ml/test_emotional_features.py
git commit -m "feat(ml): Add tempo/key/mode extraction via librosa"
```

---

### Task 4: Wire emotional features into the critic prompt and CLI

**Files:**
- Modify: `aamati_ml/src/core/llm_critic.py`
- Modify: `aamati_ml/compare_songs.py`
- Modify: `tests/aamati_ml/test_compare_songs.py`

**Interfaces:**
- Consumes: `emotional_features.extract_emotional_features(path) -> dict`,
  `emotional_scorer.classify_emotional_character(tempo_bpm, mode) -> dict`.
- Produces: `compare()`'s per-song `features` dict now additionally
  contains `tempo_bpm`, `key`, `mode`, `mode_confidence`, and
  `emotional_character` (the `label` string from
  `classify_emotional_character`) — flows unchanged into
  `route_critique`'s payload since that code already forwards the entire
  `features` dict. `main()`'s printed output additionally shows the
  emotional-character label per song.

- [ ] **Step 1: Update `_SYSTEM_PROMPT` in `llm_critic.py`**

Read the current `_SYSTEM_PROMPT` value in `aamati_ml/src/core/llm_critic.py`
before editing. Replace it with:

```python
_SYSTEM_PROMPT = (
    "You are Aamati, an AI music critic with sharp, honest taste and a real "
    "feel for emotional impact. You are given numeric mix-quality features "
    "for two or more songs (never the raw audio), which may also include "
    "tempo_bpm, key, mode ('major'/'minor'), mode_confidence, and an "
    "emotional_character label derived from tempo and mode. Weigh BOTH "
    "production/mix quality AND emotional character and feel -- don't just "
    "measure levels, describe what the song feels like and why it works or "
    "doesn't. Decide which song sounds best overall and explain why in 2-4 "
    "sentences. Respond with ONLY a JSON object: "
    "{\"preferred_index\": <int>, \"critique\": <string>}."
)
```

Since `aamati_ml/src/core/model_providers.py` already imports
`_SYSTEM_PROMPT` from `llm_critic` (per Phase 2's dedup fix), this single
change propagates to all four providers (Ollama/Claude/OpenAI/Gemini)
automatically — no changes needed in `model_providers.py`.

- [ ] **Step 2: Update the existing tests in `test_compare_songs.py` for the merged features dict, then add a new test**

Read the current content of `tests/aamati_ml/test_compare_songs.py` before
editing. Add mocks for the two new extraction calls
(`@patch("aamati_ml.compare_songs.extract_emotional_features")` and
`@patch("aamati_ml.compare_songs.classify_emotional_character")`) to each
existing test function that currently only patches `extract_audio_features`,
`route_critique`, and `JudgmentLog`, giving them return values
`{"tempo_bpm": 120.0, "key": "C", "mode": "major", "mode_confidence": 0.8}`
and `{"label": "uplifting/energetic", "descriptor": "..."}` respectively.
Then add:

```python
@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_merges_emotional_features_into_song_features(
    mock_extract_audio, mock_extract_emotional, mock_classify, mock_route_critique, mock_log_cls
):
    mock_extract_audio.return_value = FAKE_FEATURES
    mock_extract_emotional.return_value = {
        "tempo_bpm": 128.0, "key": "A", "mode": "minor", "mode_confidence": 0.7,
    }
    mock_classify.return_value = {"label": "intense/frantic", "descriptor": "fast and dark"}
    mock_route_critique.return_value = CriticVerdict(preferred_index=0, critique="ok", available=True)
    mock_log_cls.return_value = MagicMock()

    result = compare(["a.wav", "b.wav"])

    song_features = result["songs"][0]["features"]
    assert song_features["tempo_bpm"] == 128.0
    assert song_features["mode"] == "minor"
    assert song_features["emotional_character"] == "intense/frantic"
```

- [ ] **Step 3: Run tests to verify the new test fails**

Run: `pytest tests/aamati_ml/test_compare_songs.py -v`
Expected: FAIL — `compare_songs.py` doesn't import or call
`extract_emotional_features`/`classify_emotional_character` yet.

- [ ] **Step 4: Update `compare_songs.py`**

Read the current content of `aamati_ml/compare_songs.py` before editing.
Add the two new imports near the existing ones:

```python
from aamati_ml.src.core.emotional_features import extract_emotional_features
from aamati_ml.src.core.emotional_scorer import classify_emotional_character
```

In `compare()`'s song-building loop, after computing `features` (from
`_extract_features_for(path)`) and before appending to `songs`, merge in
the emotional features:

```python
        emotional = extract_emotional_features(path)
        character = classify_emotional_character(emotional["tempo_bpm"], emotional["mode"])
        merged_features = {**features, **emotional, "emotional_character": character["label"]}
        songs.append({"path": path, "features": merged_features, "score": score(merged_features)})
```

(This replaces the existing line
`songs.append({"path": path, "features": features, "score": score(features)})`
— `score()` still only reads its fixed 8 keys, so the extra keys are
harmless.)

In `main()`'s printing loop, after the existing per-song score/breakdown
printing, add:

```python
        print(f"    Feel: {song['features'].get('emotional_character', 'unknown')}")
```

- [ ] **Step 5: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_compare_songs.py -v`
Expected: PASS (5 tests)

- [ ] **Step 6: Run the full suite to confirm no regressions**

Run: `pytest tests/aamati_ml/ -v`
Expected: all tests pass (43 existing + new tests from Tasks 2-4)

- [ ] **Step 7: Commit**

```bash
git add aamati_ml/src/core/llm_critic.py aamati_ml/compare_songs.py tests/aamati_ml/test_compare_songs.py
git commit -m "feat(ml): Wire emotional character into critic prompt and CLI output"
```

---

### Task 5: Documentation

**Files:**
- Modify: `docs/COMMANDS.md`

- [ ] **Step 1: Extend the existing "Song Comparison / AI Critic" section**

Add a short paragraph after the existing provider-configuration content:

```markdown
Since Phase 3, the critic also receives tempo, key, mode, and a heuristic
emotional-character label (e.g. "uplifting/energetic", "somber/melancholic")
alongside mix-quality features, and is prompted to weigh emotional feel
together with mix quality rather than judging levels alone. The CLI prints
this label under each song's score breakdown.
```

- [ ] **Step 2: Commit**

```bash
git add docs/COMMANDS.md
git commit -m "docs: Document emotional-character critique (Phase 3)"
```

---

## Self-Review Notes

- **Spec coverage:** Tempo/key extraction (Task 3), heuristic emotional
  classification (Task 2), prompt update (Task 4 step 1), CLI wiring
  (Task 4 steps 2-6), docs (Task 5) — all spec items covered.
- **Placeholder scan:** No TBD/TODO; every step has runnable code.
- **Type consistency:** `emotional_features.extract_emotional_features`'s
  return dict keys (`tempo_bpm`, `key`, `mode`, `mode_confidence`) match
  exactly what `emotional_scorer.classify_emotional_character` and
  `compare_songs.py`'s merge step both expect.
