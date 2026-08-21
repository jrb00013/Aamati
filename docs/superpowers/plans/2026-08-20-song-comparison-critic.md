# Song Comparison / AI Critic Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Given two or more songs (WAV/MP3 in this pass — MIDI is a documented
fast-follow, see spec Non-goals), Aamati extracts objective
mix-quality features, scores them deterministically, optionally asks an LLM
critic for a written verdict, logs every judgment, and provides a manual
reward-model + RL fine-tune path that learns from that log over time.

**Architecture:** A pure-function feature/scoring core (no network, always
works) feeding an optional LLM critic layer; every critic call is logged to a
JSONL preference dataset; a separate scikit-learn reward model and a separate
`trl`-based DPO fine-tune script consume that log on demand. A single CLI
(`compare_songs.py`) wires extraction → scoring → critique → logging → print.

**Tech Stack:** Python 3, `librosa`/`soundfile` (audio features), `anthropic`
(LLM critic), scikit-learn (reward model, matches existing `aamati_ml`
patterns), `transformers`/`trl`/`peft` (DPO fine-tune), `pytest` (new test
runner for this feature — added since none exists yet for `aamati_ml`).

## Global Constraints

- No raw audio bytes are ever sent to the Anthropic API — only extracted
  numeric features (spec: "Non-goals").
- The deterministic mix-quality score must work with zero new heavy deps
  installed and zero network access — it is the fallback path.
- `data/judgments.jsonl` is user-generated data, never committed (add to
  `.gitignore`).
- `rl_finetune.py` and `llm_critic.py` live-network paths are excluded from
  CI; only their pure logic (with mocked network) is unit tested.
- Follow existing `aamati_ml/src/...` package layout and import style (relative
  imports, matches `aamati_ml/src/core/feature_extractor.py`).

---

## File Structure

- `aamati_ml/src/core/audio_features.py` — new. `extract_audio_features(path: str) -> dict`.
- `aamati_ml/src/core/mix_quality_scorer.py` — new. `score(features: dict) -> ScoreResult`.
- `aamati_ml/src/core/judgment_log.py` — new. `JudgmentLog` class: `append(entry)`, `read_all()`, `count()`.
- `aamati_ml/src/core/llm_critic.py` — new. `critique(songs: list[dict]) -> CriticVerdict`.
- `aamati_ml/src/models/reward_model.py` — new. `RewardModel` class: `train(log_path)`, `predict(features)`, `save`/`load`.
- `aamati_ml/src/models/rl_finetune.py` — new. `run_dpo_finetune(log_path, base_model, output_dir)` — manual CLI script.
- `aamati_ml/compare_songs.py` — new top-level CLI entrypoint.
- `tests/aamati_ml/test_mix_quality_scorer.py`, `test_audio_features.py`,
  `test_judgment_log.py`, `test_llm_critic.py`, `test_reward_model.py`,
  `test_compare_songs.py` — new, under a new top-level `tests/` dir (pytest
  discovers `tests/**/test_*.py`).
- `requirements.txt` — add `librosa`, `soundfile`, `anthropic`, `transformers`,
  `trl`, `peft`, `pytest`.
- `.gitignore` — add `data/judgments.jsonl` and `data/*.jsonl`.
- `docs/COMMANDS.md` — document the new CLI and manual fine-tune command.

---

### Task 1: Dependencies and data directory scaffolding

**Files:**
- Modify: `requirements.txt`
- Modify: `.gitignore`
- Create: `data/.gitkeep`

**Interfaces:**
- Produces: `data/` directory exists and is tracked (via `.gitkeep`), but
  `data/*.jsonl` inside it is ignored — later tasks write `data/judgments.jsonl`
  there.

- [ ] **Step 1: Add new dependencies to `requirements.txt`**

Append to the existing file (keep current entries `pandas`, `numpy`,
`scikit-learn`, `joblib`, `torch`, `skl2onnx` as-is):

```
librosa
soundfile
anthropic
transformers
trl
peft
pytest
```

- [ ] **Step 2: Ignore the judgment log data files**

Add to `.gitignore` (near the other data-ignoring lines):

```
data/*.jsonl
```

- [ ] **Step 3: Create the data directory placeholder**

```bash
mkdir -p data && touch data/.gitkeep
```

- [ ] **Step 4: Commit**

```bash
git add requirements.txt .gitignore data/.gitkeep
git commit -m "chore: Add deps and data dir for song-comparison critic feature"
```

---

### Task 2: Deterministic mix-quality scorer

**Files:**
- Create: `aamati_ml/src/core/mix_quality_scorer.py`
- Test: `tests/aamati_ml/test_mix_quality_scorer.py`

**Interfaces:**
- Consumes: a plain `dict` of audio features with keys:
  `integrated_lufs: float`, `true_peak_dbfs: float`,
  `clipping_ratio: float` (0.0-1.0, fraction of samples at/over full scale),
  `low_energy_ratio: float`, `mid_energy_ratio: float`, `high_energy_ratio: float`
  (three floats summing to ~1.0), `crest_factor_db: float`,
  `stereo_correlation: float` (-1.0 to 1.0).
- Produces: `ScoreResult` — a `dataclass` with `overall: float` (0-100) and
  `breakdown: dict[str, float]` (each sub-score 0-100), used by Task 6 (CLI)
  and Task 7 (reward model) as the ground-truth fallback ranking.

- [ ] **Step 1: Write failing tests for the scorer**

```python
# tests/aamati_ml/test_mix_quality_scorer.py
import pytest
from aamati_ml.src.core.mix_quality_scorer import score, ScoreResult

GOOD_MIX = {
    "integrated_lufs": -14.0,
    "true_peak_dbfs": -1.0,
    "clipping_ratio": 0.0,
    "low_energy_ratio": 0.34,
    "mid_energy_ratio": 0.33,
    "high_energy_ratio": 0.33,
    "crest_factor_db": 12.0,
    "stereo_correlation": 0.3,
}

CLIPPED_MIX = {
    **GOOD_MIX,
    "clipping_ratio": 0.05,
    "true_peak_dbfs": 0.8,
    "crest_factor_db": 3.0,
}


def test_score_returns_score_result():
    result = score(GOOD_MIX)
    assert isinstance(result, ScoreResult)


def test_good_mix_scores_higher_than_clipped_mix():
    good = score(GOOD_MIX)
    bad = score(CLIPPED_MIX)
    assert good.overall > bad.overall


def test_overall_is_bounded_0_to_100():
    result = score(GOOD_MIX)
    assert 0.0 <= result.overall <= 100.0


def test_breakdown_has_expected_keys():
    result = score(GOOD_MIX)
    assert set(result.breakdown.keys()) == {
        "loudness", "clipping", "spectral_balance", "dynamic_range", "stereo_width",
    }


def test_clipping_penalizes_score_heavily():
    clean = score(GOOD_MIX)
    clipped = score({**GOOD_MIX, "clipping_ratio": 0.1})
    assert clipped.breakdown["clipping"] < clean.breakdown["clipping"] - 30
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_mix_quality_scorer.py -v`
Expected: FAIL with `ModuleNotFoundError: No module named 'aamati_ml.src.core.mix_quality_scorer'`

- [ ] **Step 3: Implement the scorer**

```python
# aamati_ml/src/core/mix_quality_scorer.py
"""Deterministic, network-free mix-quality scoring from audio features."""

from dataclasses import dataclass, field


@dataclass
class ScoreResult:
    overall: float
    breakdown: dict = field(default_factory=dict)


def _clamp(value: float, low: float = 0.0, high: float = 100.0) -> float:
    return max(low, min(high, value))


def _score_loudness(lufs: float) -> float:
    # Streaming targets cluster around -14 LUFS; penalize distance from it.
    distance = abs(lufs - (-14.0))
    return _clamp(100.0 - distance * 8.0)


def _score_clipping(clipping_ratio: float, true_peak_dbfs: float) -> float:
    penalty = clipping_ratio * 1000.0
    if true_peak_dbfs > -0.3:
        penalty += (true_peak_dbfs - (-0.3)) * 100.0
    return _clamp(100.0 - penalty)


def _score_spectral_balance(low: float, mid: float, high: float) -> float:
    target = 1.0 / 3.0
    deviation = abs(low - target) + abs(mid - target) + abs(high - target)
    return _clamp(100.0 - deviation * 150.0)


def _score_dynamic_range(crest_factor_db: float) -> float:
    # Healthy mixes usually sit around 8-16 dB crest factor.
    if crest_factor_db < 6.0:
        return _clamp((crest_factor_db / 6.0) * 60.0)
    if crest_factor_db > 20.0:
        return _clamp(100.0 - (crest_factor_db - 20.0) * 5.0)
    return _clamp(60.0 + (min(crest_factor_db, 16.0) - 6.0) * 4.0)


def _score_stereo_width(stereo_correlation: float) -> float:
    # Fully mono (1.0) or fully out-of-phase (-1.0) are both undesirable extremes.
    ideal_distance = abs(stereo_correlation - 0.3)
    return _clamp(100.0 - ideal_distance * 80.0)


def score(features: dict) -> ScoreResult:
    breakdown = {
        "loudness": _score_loudness(features["integrated_lufs"]),
        "clipping": _score_clipping(
            features["clipping_ratio"], features["true_peak_dbfs"]
        ),
        "spectral_balance": _score_spectral_balance(
            features["low_energy_ratio"],
            features["mid_energy_ratio"],
            features["high_energy_ratio"],
        ),
        "dynamic_range": _score_dynamic_range(features["crest_factor_db"]),
        "stereo_width": _score_stereo_width(features["stereo_correlation"]),
    }
    overall = sum(breakdown.values()) / len(breakdown)
    return ScoreResult(overall=overall, breakdown=breakdown)
```

- [ ] **Step 4: Create package `__init__.py` if missing and run tests**

```bash
touch tests/__init__.py tests/aamati_ml/__init__.py
pytest tests/aamati_ml/test_mix_quality_scorer.py -v
```

Expected: PASS (5 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/mix_quality_scorer.py tests/aamati_ml/test_mix_quality_scorer.py tests/__init__.py tests/aamati_ml/__init__.py
git commit -m "feat(ml): Add deterministic mix-quality scorer"
```

---

### Task 3: Audio feature extraction

**Files:**
- Create: `aamati_ml/src/core/audio_features.py`
- Test: `tests/aamati_ml/test_audio_features.py`

**Interfaces:**
- Consumes: a filesystem path to a WAV or MP3 file.
- Produces: `extract_audio_features(path: str) -> dict` returning exactly the
  keys consumed by `mix_quality_scorer.score` in Task 2:
  `integrated_lufs`, `true_peak_dbfs`, `clipping_ratio`, `low_energy_ratio`,
  `mid_energy_ratio`, `high_energy_ratio`, `crest_factor_db`,
  `stereo_correlation`. Used by Task 6 (CLI).

- [ ] **Step 1: Write failing tests using synthetic WAV fixtures**

```python
# tests/aamati_ml/test_audio_features.py
import numpy as np
import soundfile as sf
import pytest

from aamati_ml.src.core.audio_features import extract_audio_features

SR = 44100


def _write_wav(tmp_path, name, data, sr=SR):
    path = tmp_path / name
    sf.write(str(path), data, sr)
    return str(path)


def test_extract_returns_all_expected_keys(tmp_path):
    t = np.linspace(0, 1.0, SR, endpoint=False)
    tone = 0.3 * np.sin(2 * np.pi * 440 * t)
    stereo = np.stack([tone, tone], axis=1)
    path = _write_wav(tmp_path, "tone.wav", stereo)

    features = extract_audio_features(path)

    expected_keys = {
        "integrated_lufs", "true_peak_dbfs", "clipping_ratio",
        "low_energy_ratio", "mid_energy_ratio", "high_energy_ratio",
        "crest_factor_db", "stereo_correlation",
    }
    assert expected_keys.issubset(features.keys())


def test_clipped_audio_has_higher_clipping_ratio_than_clean(tmp_path):
    t = np.linspace(0, 1.0, SR, endpoint=False)
    clean = 0.3 * np.sin(2 * np.pi * 440 * t)
    clipped = np.clip(2.0 * np.sin(2 * np.pi * 440 * t), -1.0, 1.0)

    clean_path = _write_wav(tmp_path, "clean.wav", np.stack([clean, clean], axis=1))
    clipped_path = _write_wav(tmp_path, "clipped.wav", np.stack([clipped, clipped], axis=1))

    clean_features = extract_audio_features(clean_path)
    clipped_features = extract_audio_features(clipped_path)

    assert clipped_features["clipping_ratio"] > clean_features["clipping_ratio"]


def test_silence_has_very_low_lufs(tmp_path):
    silence = np.zeros((SR, 2))
    path = _write_wav(tmp_path, "silence.wav", silence)
    features = extract_audio_features(path)
    assert features["integrated_lufs"] < -60.0


def test_mono_file_has_full_stereo_correlation(tmp_path):
    t = np.linspace(0, 1.0, SR, endpoint=False)
    tone = 0.3 * np.sin(2 * np.pi * 440 * t)
    path = _write_wav(tmp_path, "mono.wav", tone)
    features = extract_audio_features(path)
    assert features["stereo_correlation"] == pytest.approx(1.0, abs=1e-6)
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_audio_features.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement audio feature extraction**

```python
# aamati_ml/src/core/audio_features.py
"""Audio-file feature extraction for the mix-quality scorer.

All features are derived signal-processing quantities, never raw audio —
this is what gets sent onward to the LLM critic (see llm_critic.py), so
nothing here should leak raw sample data.
"""

import numpy as np
import soundfile as sf


def _to_mono(data: np.ndarray) -> np.ndarray:
    if data.ndim == 1:
        return data
    return data.mean(axis=1)


def _integrated_lufs_approx(mono: np.ndarray) -> float:
    # Simplified mean-square loudness approximation (not full ITU-R BS.1770
    # k-weighting) — good enough for relative mix-quality comparison.
    mean_square = np.mean(np.square(mono))
    if mean_square <= 1e-12:
        return -100.0
    return 10.0 * np.log10(mean_square)


def _true_peak_dbfs(data: np.ndarray) -> float:
    peak = np.max(np.abs(data)) if data.size else 0.0
    if peak <= 1e-12:
        return -100.0
    return 20.0 * np.log10(peak)


def _clipping_ratio(data: np.ndarray, threshold: float = 0.999) -> float:
    if data.size == 0:
        return 0.0
    return float(np.mean(np.abs(data) >= threshold))


def _band_energy_ratios(mono: np.ndarray, sr: int) -> tuple:
    spectrum = np.abs(np.fft.rfft(mono))
    freqs = np.fft.rfftfreq(len(mono), d=1.0 / sr)
    low_mask = freqs < 250
    mid_mask = (freqs >= 250) & (freqs < 4000)
    high_mask = freqs >= 4000

    total_energy = np.sum(spectrum ** 2) + 1e-12
    low = float(np.sum(spectrum[low_mask] ** 2) / total_energy)
    mid = float(np.sum(spectrum[mid_mask] ** 2) / total_energy)
    high = float(np.sum(spectrum[high_mask] ** 2) / total_energy)
    return low, mid, high


def _crest_factor_db(mono: np.ndarray) -> float:
    peak = np.max(np.abs(mono)) if mono.size else 0.0
    rms = np.sqrt(np.mean(np.square(mono))) if mono.size else 0.0
    if rms <= 1e-12 or peak <= 1e-12:
        return 0.0
    return 20.0 * np.log10(peak / rms)


def _stereo_correlation(data: np.ndarray) -> float:
    if data.ndim == 1 or data.shape[1] < 2:
        return 1.0
    left, right = data[:, 0], data[:, 1]
    if np.std(left) < 1e-12 or np.std(right) < 1e-12:
        return 1.0
    return float(np.corrcoef(left, right)[0, 1])


def extract_audio_features(path: str) -> dict:
    data, sr = sf.read(path, always_2d=False)
    mono = _to_mono(data)

    low, mid, high = _band_energy_ratios(mono, sr)

    return {
        "integrated_lufs": _integrated_lufs_approx(mono),
        "true_peak_dbfs": _true_peak_dbfs(data),
        "clipping_ratio": _clipping_ratio(data),
        "low_energy_ratio": low,
        "mid_energy_ratio": mid,
        "high_energy_ratio": high,
        "crest_factor_db": _crest_factor_db(mono),
        "stereo_correlation": _stereo_correlation(data),
    }
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_audio_features.py -v`
Expected: PASS (4 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/audio_features.py tests/aamati_ml/test_audio_features.py
git commit -m "feat(ml): Add audio feature extraction for WAV/MP3 inputs"
```

---

### Task 4: Judgment log

**Files:**
- Create: `aamati_ml/src/core/judgment_log.py`
- Test: `tests/aamati_ml/test_judgment_log.py`

**Interfaces:**
- Produces: `JudgmentLog(path: str)` with `.append(entry: dict) -> None`,
  `.read_all() -> list[dict]`, `.count() -> int`. Consumed by Task 5's CLI
  wiring (via Task 6) and by Task 7 (`RewardModel.train`).
- Entry schema written by callers (Task 6): `{"songs": [{"path": str,
  "features": dict}, ...], "preferred_index": int, "critique": str,
  "timestamp": str}`.

- [ ] **Step 1: Write failing tests**

```python
# tests/aamati_ml/test_judgment_log.py
from aamati_ml.src.core.judgment_log import JudgmentLog


def test_append_and_read_all_round_trips(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    log = JudgmentLog(str(log_path))

    entry = {"songs": [{"path": "a.wav", "features": {"integrated_lufs": -14.0}}],
              "preferred_index": 0, "critique": "clean mix", "timestamp": "2026-08-20T00:00:00"}
    log.append(entry)

    entries = log.read_all()
    assert entries == [entry]


def test_read_all_on_missing_file_returns_empty_list(tmp_path):
    log = JudgmentLog(str(tmp_path / "does_not_exist.jsonl"))
    assert log.read_all() == []


def test_count_matches_number_of_appended_entries(tmp_path):
    log = JudgmentLog(str(tmp_path / "judgments.jsonl"))
    for i in range(3):
        log.append({"songs": [], "preferred_index": 0, "critique": "", "timestamp": str(i)})
    assert log.count() == 3


def test_append_is_additive_across_instances(tmp_path):
    path = str(tmp_path / "judgments.jsonl")
    JudgmentLog(path).append({"songs": [], "preferred_index": 0, "critique": "one", "timestamp": "1"})
    JudgmentLog(path).append({"songs": [], "preferred_index": 0, "critique": "two", "timestamp": "2"})
    assert JudgmentLog(path).count() == 2
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_judgment_log.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement the judgment log**

```python
# aamati_ml/src/core/judgment_log.py
"""Append-only JSONL log of song-comparison judgments.

This is the preference dataset consumed later by the reward model
(reward_model.py) and the RL fine-tune script (rl_finetune.py).
"""

import json
import os


class JudgmentLog:
    def __init__(self, path: str):
        self.path = path

    def append(self, entry: dict) -> None:
        directory = os.path.dirname(self.path)
        if directory:
            os.makedirs(directory, exist_ok=True)
        with open(self.path, "a", encoding="utf-8") as f:
            f.write(json.dumps(entry) + "\n")

    def read_all(self) -> list:
        if not os.path.exists(self.path):
            return []
        entries = []
        with open(self.path, "r", encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line:
                    entries.append(json.loads(line))
        return entries

    def count(self) -> int:
        return len(self.read_all())
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_judgment_log.py -v`
Expected: PASS (4 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/judgment_log.py tests/aamati_ml/test_judgment_log.py
git commit -m "feat(ml): Add append-only judgment log for critic preference data"
```

---

### Task 5: LLM critic

**Files:**
- Create: `aamati_ml/src/core/llm_critic.py`
- Test: `tests/aamati_ml/test_llm_critic.py`

**Interfaces:**
- Consumes: `songs: list[dict]`, each `{"path": str, "features": dict}` where
  `features` matches Task 2/3's schema.
- Produces: `CriticVerdict` dataclass with `preferred_index: int`,
  `critique: str`, `available: bool` (False when the API call was skipped/
  failed). Consumed by Task 6 (CLI).
- `critique(songs, client=None)` accepts an injected client for testing;
  when `client=None` it builds a real `anthropic.Anthropic()` client from
  `ANTHROPIC_API_KEY`.

- [ ] **Step 1: Write failing tests with a mocked Anthropic client**

```python
# tests/aamati_ml/test_llm_critic.py
from unittest.mock import MagicMock
import pytest

from aamati_ml.src.core.llm_critic import critique, CriticVerdict

SONGS = [
    {"path": "a.wav", "features": {"integrated_lufs": -14.0, "clipping_ratio": 0.0}},
    {"path": "b.wav", "features": {"integrated_lufs": -8.0, "clipping_ratio": 0.05}},
]


def _mock_client_returning(text: str):
    client = MagicMock()
    response = MagicMock()
    content_block = MagicMock()
    content_block.text = text
    response.content = [content_block]
    client.messages.create.return_value = response
    return client


def test_critique_parses_verdict_json():
    client = _mock_client_returning('{"preferred_index": 0, "critique": "Song A is cleaner."}')
    result = critique(SONGS, client=client)
    assert isinstance(result, CriticVerdict)
    assert result.preferred_index == 0
    assert "cleaner" in result.critique
    assert result.available is True


def test_critique_sends_only_features_not_raw_audio():
    client = _mock_client_returning('{"preferred_index": 1, "critique": "ok"}')
    critique(SONGS, client=client)
    call_kwargs = client.messages.create.call_args.kwargs
    sent_text = str(call_kwargs)
    assert "a.wav" not in sent_text or "integrated_lufs" in sent_text
    assert "raw_audio" not in sent_text


def test_critique_handles_client_exception_gracefully():
    client = MagicMock()
    client.messages.create.side_effect = RuntimeError("network down")
    result = critique(SONGS, client=client)
    assert result.available is False
    assert result.preferred_index is None


def test_critique_handles_malformed_json_gracefully():
    client = _mock_client_returning("not json at all")
    result = critique(SONGS, client=client)
    assert result.available is False
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_llm_critic.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement the LLM critic**

```python
# aamati_ml/src/core/llm_critic.py
"""LLM-based music critic layer.

Sends only extracted numeric features for each song (never raw audio) to
the Claude API and asks for a written critique plus a preference verdict.
Always degrades gracefully to available=False on any failure so the CLI
(compare_songs.py) can fall back to the deterministic mix-quality score.
"""

import json
import os
from dataclasses import dataclass
from typing import Optional


@dataclass
class CriticVerdict:
    preferred_index: Optional[int]
    critique: str
    available: bool


_SYSTEM_PROMPT = (
    "You are Aamati, an AI music critic with sharp, honest taste. You are "
    "given numeric mix-quality features for two or more songs (never the "
    "raw audio). Decide which song sounds best from a production/mix-quality "
    "standpoint and explain why in 2-4 sentences. Respond with ONLY a JSON "
    "object: {\"preferred_index\": <int>, \"critique\": <string>}."
)


def _build_client():
    import anthropic

    return anthropic.Anthropic(api_key=os.environ.get("ANTHROPIC_API_KEY"))


def critique(songs: list, client=None) -> CriticVerdict:
    if client is None:
        if not os.environ.get("ANTHROPIC_API_KEY"):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        try:
            client = _build_client()
        except Exception:
            return CriticVerdict(preferred_index=None, critique="", available=False)

    payload = [
        {"index": i, "features": song["features"]} for i, song in enumerate(songs)
    ]

    try:
        response = client.messages.create(
            model="claude-sonnet-4-5",
            max_tokens=512,
            system=_SYSTEM_PROMPT,
            messages=[{"role": "user", "content": json.dumps(payload)}],
        )
        text = response.content[0].text
        parsed = json.loads(text)
        return CriticVerdict(
            preferred_index=int(parsed["preferred_index"]),
            critique=str(parsed["critique"]),
            available=True,
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_llm_critic.py -v`
Expected: PASS (4 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/llm_critic.py tests/aamati_ml/test_llm_critic.py
git commit -m "feat(ml): Add LLM critic layer with graceful fallback"
```

---

### Task 6: `compare_songs.py` CLI

**Files:**
- Create: `aamati_ml/compare_songs.py`
- Test: `tests/aamati_ml/test_compare_songs.py`

**Interfaces:**
- Consumes: `mix_quality_scorer.score`, `audio_features.extract_audio_features`,
  `llm_critic.critique`, `judgment_log.JudgmentLog` (all from prior tasks).
- Produces: `compare(paths: list[str]) -> dict` (the testable core, no
  `print`/CLI parsing inside it) with keys `{"songs": [{"path", "features",
  "score": ScoreResult}, ...], "verdict": CriticVerdict, "winner_index": int}`.
  `main()` wraps `compare()` with `argparse` and printing, called from
  `if __name__ == "__main__"`.
- `winner_index` = critic's `preferred_index` when `verdict.available`,
  otherwise the index of the highest `score.overall`.

- [ ] **Step 1: Write failing tests for `compare()`**

```python
# tests/aamati_ml/test_compare_songs.py
from unittest.mock import patch, MagicMock

from aamati_ml.compare_songs import compare
from aamati_ml.src.core.llm_critic import CriticVerdict
from aamati_ml.src.core.mix_quality_scorer import ScoreResult

FAKE_FEATURES = {
    "integrated_lufs": -14.0, "true_peak_dbfs": -1.0, "clipping_ratio": 0.0,
    "low_energy_ratio": 0.33, "mid_energy_ratio": 0.33, "high_energy_ratio": 0.34,
    "crest_factor_db": 12.0, "stereo_correlation": 0.3,
}


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_uses_llm_verdict_when_available(mock_extract, mock_critique, mock_log_cls):
    mock_extract.return_value = FAKE_FEATURES
    mock_critique.return_value = CriticVerdict(preferred_index=1, critique="B is better", available=True)
    mock_log_cls.return_value = MagicMock()

    result = compare(["a.wav", "b.wav"])

    assert result["winner_index"] == 1
    assert result["verdict"].available is True


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_falls_back_to_score_when_llm_unavailable(mock_extract, mock_critique, mock_log_cls):
    mock_extract.side_effect = [
        FAKE_FEATURES,
        {**FAKE_FEATURES, "clipping_ratio": 0.2, "true_peak_dbfs": 1.0},
    ]
    mock_critique.return_value = CriticVerdict(preferred_index=None, critique="", available=False)
    mock_log_cls.return_value = MagicMock()

    result = compare(["clean.wav", "clipped.wav"])

    assert result["winner_index"] == 0


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_logs_the_judgment(mock_extract, mock_critique, mock_log_cls):
    mock_extract.return_value = FAKE_FEATURES
    mock_critique.return_value = CriticVerdict(preferred_index=0, critique="fine", available=True)
    mock_log_instance = MagicMock()
    mock_log_cls.return_value = mock_log_instance

    compare(["a.wav", "b.wav"])

    mock_log_instance.append.assert_called_once()
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_compare_songs.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement `compare_songs.py`**

```python
# aamati_ml/compare_songs.py
"""CLI: compare two or more songs and report which sounds best.

Usage:
    python3 aamati_ml/compare_songs.py song_a.wav song_b.wav [song_c.mid ...]
"""

import argparse
import datetime
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from aamati_ml.src.core.audio_features import extract_audio_features
from aamati_ml.src.core.mix_quality_scorer import score
from aamati_ml.src.core.llm_critic import critique
from aamati_ml.src.core.judgment_log import JudgmentLog

_AUDIO_EXTENSIONS = {".wav", ".mp3"}
_DEFAULT_LOG_PATH = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "judgments.jsonl"
)


def _extract_features_for(path: str) -> dict:
    ext = os.path.splitext(path)[1].lower()
    if ext in _AUDIO_EXTENSIONS:
        return extract_audio_features(path)
    raise ValueError(
        f"Unsupported file type '{ext}' for {path}. MIDI support reuses the "
        "existing aamati_ml groove/mood pipeline (see aamati_ml/main.py --mode extract)."
    )


def compare(paths: list, log_path: str = _DEFAULT_LOG_PATH) -> dict:
    songs = []
    for path in paths:
        try:
            features = _extract_features_for(path)
        except Exception as exc:
            print(f"Skipping {path}: {exc}", file=sys.stderr)
            continue
        songs.append({"path": path, "features": features, "score": score(features)})

    if len(songs) < 2:
        raise ValueError("Need at least 2 successfully-analyzed songs to compare.")

    verdict = critique([{"path": s["path"], "features": s["features"]} for s in songs])

    if verdict.available and verdict.preferred_index is not None:
        winner_index = verdict.preferred_index
    else:
        winner_index = max(range(len(songs)), key=lambda i: songs[i]["score"].overall)

    JudgmentLog(log_path).append({
        "songs": [{"path": s["path"], "features": s["features"]} for s in songs],
        "preferred_index": winner_index,
        "critique": verdict.critique,
        "timestamp": datetime.datetime.utcnow().isoformat(),
    })

    return {"songs": songs, "verdict": verdict, "winner_index": winner_index}


def main():
    parser = argparse.ArgumentParser(description="Compare songs and pick the best-sounding one.")
    parser.add_argument("paths", nargs="+", help="Paths to WAV/MP3 files to compare")
    args = parser.parse_args()

    result = compare(args.paths)

    for i, song in enumerate(result["songs"]):
        marker = "WINNER" if i == result["winner_index"] else ""
        print(f"\n[{i}] {song['path']} {marker}")
        print(f"    Mix-quality score: {song['score'].overall:.1f}/100")
        for name, value in song["score"].breakdown.items():
            print(f"      {name}: {value:.1f}")

    if result["verdict"].available:
        print(f"\nCritic: {result['verdict'].critique}")
    else:
        print("\n(LLM critic unavailable — ranking is from the mix-quality score only.)")


if __name__ == "__main__":
    main()
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_compare_songs.py -v`
Expected: PASS (3 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/compare_songs.py tests/aamati_ml/test_compare_songs.py
git commit -m "feat(ml): Add compare_songs CLI wiring extraction, scoring, and critic"
```

---

### Task 7: Reward model

**Files:**
- Create: `aamati_ml/src/models/reward_model.py`
- Test: `tests/aamati_ml/test_reward_model.py`

**Interfaces:**
- Consumes: `JudgmentLog.read_all()` entries (Task 4's schema).
- Produces: `RewardModel` class: `.train(log_path: str, min_entries: int = 20) -> None`
  (raises `ValueError` if fewer than `min_entries` logged judgments exist),
  `.predict(features: dict) -> float`, `.save(path: str)`, `.load(path: str)`
  (classmethod). Consumed by Task 8's fine-tune script as the reward signal.

- [ ] **Step 1: Write failing tests**

```python
# tests/aamati_ml/test_reward_model.py
import json
import pytest

from aamati_ml.src.models.reward_model import RewardModel

FEATURE_KEYS = [
    "integrated_lufs", "true_peak_dbfs", "clipping_ratio",
    "low_energy_ratio", "mid_energy_ratio", "high_energy_ratio",
    "crest_factor_db", "stereo_correlation",
]


def _write_log(path, n):
    with open(path, "w", encoding="utf-8") as f:
        for i in range(n):
            good = {k: 0.0 for k in FEATURE_KEYS}
            good["integrated_lufs"] = -14.0
            good["clipping_ratio"] = 0.0
            bad = {k: 0.0 for k in FEATURE_KEYS}
            bad["integrated_lufs"] = -14.0
            bad["clipping_ratio"] = 0.2
            entry = {
                "songs": [{"path": "good.wav", "features": good}, {"path": "bad.wav", "features": bad}],
                "preferred_index": 0,
                "critique": "good.wav is cleaner",
                "timestamp": str(i),
            }
            f.write(json.dumps(entry) + "\n")


def test_train_raises_below_minimum_entries(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    _write_log(log_path, 5)
    model = RewardModel()
    with pytest.raises(ValueError):
        model.train(str(log_path), min_entries=20)


def test_train_succeeds_with_enough_entries(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    _write_log(log_path, 25)
    model = RewardModel()
    model.train(str(log_path), min_entries=20)
    good = {k: 0.0 for k in FEATURE_KEYS}
    good["integrated_lufs"] = -14.0
    good["clipping_ratio"] = 0.0
    bad = {**good, "clipping_ratio": 0.2}
    assert model.predict(good) > model.predict(bad)


def test_save_and_load_round_trip(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    _write_log(log_path, 25)
    model = RewardModel()
    model.train(str(log_path), min_entries=20)
    save_path = tmp_path / "reward_model.joblib"
    model.save(str(save_path))

    loaded = RewardModel.load(str(save_path))
    good = {k: 0.0 for k in FEATURE_KEYS}
    good["integrated_lufs"] = -14.0
    assert loaded.predict(good) == pytest.approx(model.predict(good))
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_reward_model.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement the reward model**

```python
# aamati_ml/src/models/reward_model.py
"""Reward model learned from logged LLM-critic preference judgments.

Trains a regressor to predict "how much the critic liked this song's
features" so that later comparisons (and rl_finetune.py) don't have to
call the LLM every time.
"""

from joblib import dump, load
from sklearn.ensemble import RandomForestRegressor

from ..core.judgment_log import JudgmentLog

_FEATURE_KEYS = [
    "integrated_lufs", "true_peak_dbfs", "clipping_ratio",
    "low_energy_ratio", "mid_energy_ratio", "high_energy_ratio",
    "crest_factor_db", "stereo_correlation",
]


def _vectorize(features: dict) -> list:
    return [features[key] for key in _FEATURE_KEYS]


class RewardModel:
    def __init__(self):
        self._regressor = None

    def train(self, log_path: str, min_entries: int = 20) -> None:
        entries = JudgmentLog(log_path).read_all()
        if len(entries) < min_entries:
            raise ValueError(
                f"Need at least {min_entries} logged judgments to train a reward "
                f"model, found {len(entries)}. Keep running compare_songs.py to "
                "accumulate more comparisons."
            )

        X, y = [], []
        for entry in entries:
            preferred = entry["preferred_index"]
            for i, song in enumerate(entry["songs"]):
                X.append(_vectorize(song["features"]))
                y.append(1.0 if i == preferred else 0.0)

        regressor = RandomForestRegressor(n_estimators=100, random_state=42)
        regressor.fit(X, y)
        self._regressor = regressor

    def predict(self, features: dict) -> float:
        if self._regressor is None:
            raise RuntimeError("RewardModel must be trained or loaded before predicting.")
        return float(self._regressor.predict([_vectorize(features)])[0])

    def save(self, path: str) -> None:
        dump(self._regressor, path)

    @classmethod
    def load(cls, path: str) -> "RewardModel":
        instance = cls()
        instance._regressor = load(path)
        return instance
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_reward_model.py -v`
Expected: PASS (3 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/models/reward_model.py tests/aamati_ml/test_reward_model.py
git commit -m "feat(ml): Add reward model trained from logged critic judgments"
```

---

### Task 8: RL fine-tune script (manual, DPO)

**Files:**
- Create: `aamati_ml/src/models/rl_finetune.py`
- Test: `tests/aamati_ml/test_rl_finetune.py` (tests only the pure
  data-preparation function; the actual `trl` training call is not run in
  CI — see Global Constraints).

**Interfaces:**
- Consumes: `JudgmentLog.read_all()` entries.
- Produces: `build_dpo_dataset(log_path: str) -> list[dict]` — pure function,
  each item `{"prompt": str, "chosen": str, "rejected": str}` — this is the
  testable core. `run_dpo_finetune(log_path, base_model, output_dir)` wraps
  it with `trl.DPOTrainer` and is invoked only via `python3 -m
  aamati_ml.src.models.rl_finetune --log-path ... --base-model ... --output-dir ...`,
  never imported by `compare_songs.py`.

- [ ] **Step 1: Write failing test for the pure dataset-building function**

```python
# tests/aamati_ml/test_rl_finetune.py
import json

from aamati_ml.src.models.rl_finetune import build_dpo_dataset


def test_build_dpo_dataset_pairs_preferred_and_rejected(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    entry = {
        "songs": [
            {"path": "a.wav", "features": {"integrated_lufs": -14.0}},
            {"path": "b.wav", "features": {"integrated_lufs": -6.0}},
        ],
        "preferred_index": 0,
        "critique": "A is cleaner and better balanced.",
        "timestamp": "2026-08-20T00:00:00",
    }
    log_path.write_text(json.dumps(entry) + "\n", encoding="utf-8")

    dataset = build_dpo_dataset(str(log_path))

    assert len(dataset) == 1
    item = dataset[0]
    assert "a.wav" in item["prompt"] and "b.wav" in item["prompt"]
    assert item["chosen"] == "A is cleaner and better balanced."
    assert "rejected" in item


def test_build_dpo_dataset_skips_entries_without_critique_text(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    entry = {
        "songs": [{"path": "a.wav", "features": {}}, {"path": "b.wav", "features": {}}],
        "preferred_index": 0,
        "critique": "",
        "timestamp": "1",
    }
    log_path.write_text(json.dumps(entry) + "\n", encoding="utf-8")

    dataset = build_dpo_dataset(str(log_path))
    assert dataset == []
```

- [ ] **Step 2: Run test to verify it fails**

Run: `pytest tests/aamati_ml/test_rl_finetune.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement `rl_finetune.py`**

```python
# aamati_ml/src/models/rl_finetune.py
"""Manual DPO fine-tune of a small local LM using logged critic judgments
as preference pairs.

Run manually (never called from compare_songs.py or CI):
    python3 -m aamati_ml.src.models.rl_finetune \
        --log-path data/judgments.jsonl \
        --base-model <hf-model-id> \
        --output-dir aamati_ml/models/trained/critic_dpo

Requires enough logged comparisons (see MIN_ENTRIES) to be worth running.
"""

import argparse
import json
import os

from ..core.judgment_log import JudgmentLog

MIN_ENTRIES = 20


def build_dpo_dataset(log_path: str) -> list:
    """Turn logged judgments into DPO-style {prompt, chosen, rejected} triples.

    Pure function, no ML deps — this is what's unit tested; the training
    loop below imports trl/transformers lazily so importing this module
    doesn't require those heavy deps.
    """
    dataset = []
    for entry in JudgmentLog(log_path).read_all():
        critique = entry.get("critique", "").strip()
        if not critique:
            continue
        songs = entry["songs"]
        preferred = entry["preferred_index"]
        rejected_index = 1 - preferred if len(songs) == 2 else (preferred + 1) % len(songs)

        prompt = "Which of these songs sounds better?\n" + "\n".join(
            f"- {song['path']}: {json.dumps(song['features'])}" for song in songs
        )
        rejected_text = (
            f"{songs[rejected_index]['path']} sounds better." if len(songs) > 1 else ""
        )
        dataset.append({"prompt": prompt, "chosen": critique, "rejected": rejected_text})
    return dataset


def run_dpo_finetune(log_path: str, base_model: str, output_dir: str) -> None:
    entries = JudgmentLog(log_path).read_all()
    if len(entries) < MIN_ENTRIES:
        raise ValueError(
            f"Need at least {MIN_ENTRIES} logged judgments to fine-tune, "
            f"found {len(entries)}. Keep running compare_songs.py first."
        )

    dataset_rows = build_dpo_dataset(log_path)
    if not dataset_rows:
        raise ValueError("No usable (critique-bearing) judgments found to build a DPO dataset from.")

    # Heavy deps imported lazily so this module stays importable/testable
    # without transformers/trl/peft installed.
    from datasets import Dataset
    from transformers import AutoModelForCausalLM, AutoTokenizer
    from trl import DPOConfig, DPOTrainer

    tokenizer = AutoTokenizer.from_pretrained(base_model)
    model = AutoModelForCausalLM.from_pretrained(base_model)
    train_dataset = Dataset.from_list(dataset_rows)

    config = DPOConfig(output_dir=output_dir, num_train_epochs=1, per_device_train_batch_size=1)
    trainer = DPOTrainer(model=model, args=config, train_dataset=train_dataset, tokenizer=tokenizer)
    trainer.train()
    trainer.save_model(output_dir)


def main():
    parser = argparse.ArgumentParser(description="Manually DPO fine-tune the critic model.")
    parser.add_argument("--log-path", default=os.path.join("data", "judgments.jsonl"))
    parser.add_argument("--base-model", required=True)
    parser.add_argument("--output-dir", required=True)
    args = parser.parse_args()
    run_dpo_finetune(args.log_path, args.base_model, args.output_dir)


if __name__ == "__main__":
    main()
```

- [ ] **Step 4: Run test to verify it passes**

Run: `pytest tests/aamati_ml/test_rl_finetune.py -v`
Expected: PASS (2 tests) — note this only exercises `build_dpo_dataset`;
`run_dpo_finetune` needs `transformers`/`trl`/`peft` installed and is not
covered by an automated test per the Global Constraints.

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/models/rl_finetune.py tests/aamati_ml/test_rl_finetune.py
git commit -m "feat(ml): Add manual DPO fine-tune script driven by judgment log"
```

---

### Task 9: Documentation

**Files:**
- Modify: `docs/COMMANDS.md`
- Modify: `README.md`

**Interfaces:**
- No code interfaces — documentation only, describing Tasks 1-8's CLI and
  manual fine-tune entrypoints for future readers.

- [ ] **Step 1: Add a "Song comparison / AI critic" section to `docs/COMMANDS.md`**

Append:

```markdown
## Song Comparison / AI Critic

Compare two or more songs and get a mix-quality score plus an LLM critique:

\`\`\`bash
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav
\`\`\`

Set `ANTHROPIC_API_KEY` to enable the LLM critique; without it, ranking
falls back to the deterministic mix-quality score only. Every comparison is
logged to `data/judgments.jsonl`.

Once you've logged at least 20 comparisons, you can manually fine-tune a
local critic model on that preference data:

\`\`\`bash
python3 -m aamati_ml.src.models.rl_finetune \\
    --log-path data/judgments.jsonl \\
    --base-model <huggingface-model-id> \\
    --output-dir aamati_ml/models/trained/critic_dpo
\`\`\`

This is a manual, explicit step — it is never triggered automatically.
```

- [ ] **Step 2: Add a short mention under README's "ML System Usage" section**

Insert after the existing "### Predictions" subsection in `README.md`:

```markdown
### Song Comparison / AI Critic
\`\`\`bash
# Compare songs and get a mix-quality score + LLM critique
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav

# See docs/COMMANDS.md for the manual reward-model / fine-tune workflow
\`\`\`
```

- [ ] **Step 3: Commit**

```bash
git add docs/COMMANDS.md README.md
git commit -m "docs: Document song-comparison CLI and manual fine-tune workflow"
```

---

## Self-Review Notes

- **Spec coverage:** All spec items map to Tasks 2-8. MIDI support is an
  explicit non-goal for this pass (spec updated accordingly) since the
  existing MIDI pipeline's output schema (mood/groove labels) doesn't match
  the mix-quality feature dict the scorer/critic/reward-model consume; Task 6
  raises a clear, documented error for `.mid` inputs pointing at the existing
  `aamati_ml/main.py --mode predict` entrypoint instead of silently failing.
- **Placeholder scan:** No TBD/TODO; every step has runnable code.
- **Type consistency:** `features` dict keys are identical across
  `mix_quality_scorer.py`, `audio_features.py`, `llm_critic.py`,
  `compare_songs.py`, `reward_model.py`, and `rl_finetune.py`.
