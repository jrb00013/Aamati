# Multi-Provider Critic Router Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Generalize the single hardcoded Claude critic call into a
provider-agnostic router supporting local Ollama plus Claude/OpenAI/Gemini
cloud fallbacks, and fold Aamati's own deterministic mix-quality score into
the reward model's training target.

**Architecture:** New `model_providers.py` holds one function per new
backend (Ollama/OpenAI/Gemini), each with the identical
`(songs) -> CriticVerdict` shape already established by
`llm_critic.critique`. A new `critic_router.py` tries providers in
configured order and returns the first success. `compare_songs.py` swaps
its direct Claude call for the router. `reward_model.py`'s target becomes a
blend of the deterministic score and critic preference.

**Tech Stack:** `httpx` (Ollama HTTP calls), `openai` and
`google-generativeai` SDKs (lazy-imported), reusing existing `CriticVerdict`
dataclass from `aamati_ml/src/core/llm_critic.py`.

## Global Constraints

- Every new provider function must degrade to `CriticVerdict(available=False)`
  on ANY failure (missing SDK, missing API key/unreachable server, network
  error, malformed JSON, out-of-range `preferred_index`) — never raise.
- Every provider sends only extracted numeric features, never raw audio or
  file paths' worth of audio data (same constraint as Phase 1's Claude
  provider).
- `route_critique` never raises; it always returns a `CriticVerdict`.
- No changes to `judgment_log.py`'s entry schema.
- Follow existing `aamati_ml/src/core/` module conventions (module-level
  dataclasses/functions, lazy heavy imports, graceful except-all around
  network/SDK calls) as established in `llm_critic.py`.

---

## File Structure

- `aamati_ml/src/core/model_providers.py` — new. `ollama_critique`,
  `openai_critique`, `gemini_critique`, shared `_parse_verdict` helper.
- `aamati_ml/src/core/critic_router.py` — new. `PROVIDERS` registry,
  `route_critique(songs, providers=None) -> CriticVerdict`.
- `aamati_ml/compare_songs.py` — modify: use `route_critique` instead of
  `critique`; add `--provider` flag; thread `providers` through `compare()`.
- `aamati_ml/src/models/reward_model.py` — modify: blend deterministic
  score into `train()`'s target.
- `requirements.txt` — add `httpx`, `openai`, `google-generativeai`.
- Tests: `tests/aamati_ml/test_model_providers.py`,
  `tests/aamati_ml/test_critic_router.py`; extend
  `tests/aamati_ml/test_compare_songs.py` and
  `tests/aamati_ml/test_reward_model.py`.

---

### Task 1: Dependencies

**Files:**
- Modify: `requirements.txt`

**Interfaces:**
- Produces: `httpx`, `openai`, `google-generativeai` available for later
  tasks' lazy imports.

- [ ] **Step 1: Append new dependencies**

Append to `requirements.txt` (after the existing `pytest` line):

```
httpx
openai
google-generativeai
```

- [ ] **Step 2: Commit**

```bash
git add requirements.txt
git commit -m "chore: Add deps for multi-provider critic router (httpx, openai, google-generativeai)"
```

---

### Task 2: Provider functions (Ollama, OpenAI, Gemini)

**Files:**
- Create: `aamati_ml/src/core/model_providers.py`
- Test: `tests/aamati_ml/test_model_providers.py`

**Interfaces:**
- Consumes: `songs: list[dict]`, each `{"path": str, "features": dict}`
  (same shape `llm_critic.critique` already consumes).
- Produces: `ollama_critique(songs, base_url=None, model=None, client=None) -> CriticVerdict`,
  `openai_critique(songs, client=None) -> CriticVerdict`,
  `gemini_critique(songs, client=None) -> CriticVerdict`. All return
  `aamati_ml.src.core.llm_critic.CriticVerdict` (import and reuse that
  dataclass — do not redefine it). Consumed by Task 3's router.
- `_parse_verdict(text: str, num_songs: int) -> Optional[dict]` — shared
  helper returning `{"preferred_index": int, "critique": str}` or `None` on
  any parse/validation failure (mirrors the bounds-check already in
  `llm_critic.critique`).

- [ ] **Step 1: Write failing tests**

```python
# tests/aamati_ml/test_model_providers.py
from unittest.mock import MagicMock, patch

from aamati_ml.src.core.llm_critic import CriticVerdict
from aamati_ml.src.core.model_providers import (
    ollama_critique,
    openai_critique,
    gemini_critique,
    _parse_verdict,
)

SONGS = [
    {"path": "a.wav", "features": {"integrated_lufs": -14.0, "clipping_ratio": 0.0}},
    {"path": "b.wav", "features": {"integrated_lufs": -8.0, "clipping_ratio": 0.05}},
]


def test_parse_verdict_valid_json():
    result = _parse_verdict('{"preferred_index": 1, "critique": "B wins"}', num_songs=2)
    assert result == {"preferred_index": 1, "critique": "B wins"}


def test_parse_verdict_out_of_range_index_returns_none():
    assert _parse_verdict('{"preferred_index": 5, "critique": "x"}', num_songs=2) is None


def test_parse_verdict_malformed_json_returns_none():
    assert _parse_verdict("not json", num_songs=2) is None


def test_ollama_critique_success():
    mock_client = MagicMock()
    mock_response = MagicMock()
    mock_response.status_code = 200
    mock_response.json.return_value = {
        "response": '{"preferred_index": 0, "critique": "A is cleaner"}'
    }
    mock_client.post.return_value = mock_response

    result = ollama_critique(SONGS, client=mock_client)

    assert isinstance(result, CriticVerdict)
    assert result.available is True
    assert result.preferred_index == 0


def test_ollama_critique_connection_error_degrades_gracefully():
    mock_client = MagicMock()
    mock_client.post.side_effect = RuntimeError("connection refused")

    result = ollama_critique(SONGS, client=mock_client)

    assert result.available is False
    assert result.preferred_index is None


def test_openai_critique_success():
    mock_client = MagicMock()
    mock_message = MagicMock()
    mock_message.content = '{"preferred_index": 1, "critique": "B wins"}'
    mock_choice = MagicMock()
    mock_choice.message = mock_message
    mock_response = MagicMock()
    mock_response.choices = [mock_choice]
    mock_client.chat.completions.create.return_value = mock_response

    result = openai_critique(SONGS, client=mock_client)

    assert result.available is True
    assert result.preferred_index == 1


def test_openai_critique_exception_degrades_gracefully():
    mock_client = MagicMock()
    mock_client.chat.completions.create.side_effect = RuntimeError("api down")

    result = openai_critique(SONGS, client=mock_client)

    assert result.available is False


def test_gemini_critique_success():
    mock_client = MagicMock()
    mock_response = MagicMock()
    mock_response.text = '{"preferred_index": 0, "critique": "A wins"}'
    mock_client.generate_content.return_value = mock_response

    result = gemini_critique(SONGS, client=mock_client)

    assert result.available is True
    assert result.preferred_index == 0


def test_gemini_critique_exception_degrades_gracefully():
    mock_client = MagicMock()
    mock_client.generate_content.side_effect = RuntimeError("quota exceeded")

    result = gemini_critique(SONGS, client=mock_client)

    assert result.available is False
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_model_providers.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement `model_providers.py`**

```python
# aamati_ml/src/core/model_providers.py
"""Additional critic backends (Ollama, OpenAI, Gemini) sharing the same
CriticVerdict contract as the Claude provider in llm_critic.py.

Every function here degrades to CriticVerdict(available=False) on any
failure -- missing SDK, unreachable server, missing API key, malformed
response -- and never raises. Only extracted numeric features are ever
sent, never raw audio.
"""

import json
import os
from typing import Optional

from .llm_critic import CriticVerdict

_SYSTEM_PROMPT = (
    "You are Aamati, an AI music critic with sharp, honest taste. You are "
    "given numeric mix-quality features for two or more songs (never the "
    "raw audio). Decide which song sounds best from a production/mix-quality "
    "standpoint and explain why in 2-4 sentences. Respond with ONLY a JSON "
    "object: {\"preferred_index\": <int>, \"critique\": <string>}."
)


def _build_payload(songs: list) -> str:
    payload = [
        {"index": i, "features": song["features"]} for i, song in enumerate(songs)
    ]
    return json.dumps(payload)


def _parse_verdict(text: str, num_songs: int) -> Optional[dict]:
    try:
        parsed = json.loads(text)
        preferred_index = int(parsed["preferred_index"])
        if not (0 <= preferred_index < num_songs):
            return None
        return {"preferred_index": preferred_index, "critique": str(parsed["critique"])}
    except Exception:
        return None


def ollama_critique(songs: list, base_url: str = None, model: str = None, client=None) -> CriticVerdict:
    base_url = base_url or os.environ.get("OLLAMA_BASE_URL", "http://localhost:11434")
    model = model or os.environ.get("OLLAMA_MODEL", "llama3.1")

    try:
        if client is None:
            import httpx

            client = httpx.Client(timeout=30.0)

        prompt = f"{_SYSTEM_PROMPT}\n\n{_build_payload(songs)}"
        response = client.post(
            f"{base_url}/api/generate",
            json={"model": model, "prompt": prompt, "stream": False},
        )
        if getattr(response, "status_code", 200) != 200:
            return CriticVerdict(preferred_index=None, critique="", available=False)

        text = response.json()["response"]
        parsed = _parse_verdict(text, len(songs))
        if parsed is None:
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=parsed["preferred_index"], critique=parsed["critique"], available=True
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)


def openai_critique(songs: list, client=None) -> CriticVerdict:
    if client is None:
        if not os.environ.get("OPENAI_API_KEY"):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        try:
            import openai

            client = openai.OpenAI(api_key=os.environ.get("OPENAI_API_KEY"))
        except Exception:
            return CriticVerdict(preferred_index=None, critique="", available=False)

    try:
        response = client.chat.completions.create(
            model="gpt-4o-mini",
            messages=[
                {"role": "system", "content": _SYSTEM_PROMPT},
                {"role": "user", "content": _build_payload(songs)},
            ],
            timeout=30.0,
        )
        text = response.choices[0].message.content
        parsed = _parse_verdict(text, len(songs))
        if parsed is None:
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=parsed["preferred_index"], critique=parsed["critique"], available=True
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)


def gemini_critique(songs: list, client=None) -> CriticVerdict:
    if client is None:
        if not os.environ.get("GOOGLE_API_KEY"):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        try:
            import google.generativeai as genai

            genai.configure(api_key=os.environ.get("GOOGLE_API_KEY"))
            client = genai.GenerativeModel("gemini-1.5-flash")
        except Exception:
            return CriticVerdict(preferred_index=None, critique="", available=False)

    try:
        prompt = f"{_SYSTEM_PROMPT}\n\n{_build_payload(songs)}"
        response = client.generate_content(prompt)
        parsed = _parse_verdict(response.text, len(songs))
        if parsed is None:
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=parsed["preferred_index"], critique=parsed["critique"], available=True
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_model_providers.py -v`
Expected: PASS (9 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/model_providers.py tests/aamati_ml/test_model_providers.py
git commit -m "feat(ml): Add Ollama, OpenAI, and Gemini critic providers"
```

---

### Task 3: Critic router

**Files:**
- Create: `aamati_ml/src/core/critic_router.py`
- Test: `tests/aamati_ml/test_critic_router.py`

**Interfaces:**
- Consumes: `songs: list[dict]` (same shape as Task 2); reads
  `AAMATI_CRITIC_PROVIDERS` env var (comma-separated provider names).
- Produces: `route_critique(songs, providers: list = None) -> CriticVerdict`;
  `PROVIDERS: dict[str, Callable]` registry mapping `"ollama"` →
  `model_providers.ollama_critique`, `"claude"` → `llm_critic.critique`,
  `"openai"` → `model_providers.openai_critique`, `"gemini"` →
  `model_providers.gemini_critique`. Consumed by Task 4's CLI.

- [ ] **Step 1: Write failing tests using monkeypatched registry entries**

```python
# tests/aamati_ml/test_critic_router.py
from unittest.mock import patch

from aamati_ml.src.core.llm_critic import CriticVerdict
from aamati_ml.src.core.critic_router import route_critique, PROVIDERS

SONGS = [{"path": "a.wav", "features": {}}, {"path": "b.wav", "features": {}}]


def _fake_provider(available, preferred_index=0, critique_text=""):
    def _fn(songs, **kwargs):
        return CriticVerdict(preferred_index=preferred_index if available else None,
                              critique=critique_text, available=available)
    return _fn


def test_route_critique_returns_first_available_provider():
    fake_registry = {
        "ollama": _fake_provider(available=False),
        "claude": _fake_provider(available=True, preferred_index=1, critique_text="claude wins"),
    }
    with patch.dict(PROVIDERS, fake_registry, clear=True):
        result = route_critique(SONGS, providers=["ollama", "claude"])
    assert result.available is True
    assert result.preferred_index == 1
    assert result.critique == "claude wins"


def test_route_critique_stops_at_first_success_without_calling_later_providers():
    calls = []

    def ollama_fn(songs, **kwargs):
        calls.append("ollama")
        return CriticVerdict(preferred_index=0, critique="ollama wins", available=True)

    def claude_fn(songs, **kwargs):
        calls.append("claude")
        return CriticVerdict(preferred_index=1, critique="claude wins", available=True)

    with patch.dict(PROVIDERS, {"ollama": ollama_fn, "claude": claude_fn}, clear=True):
        result = route_critique(SONGS, providers=["ollama", "claude"])

    assert calls == ["ollama"]
    assert result.critique == "ollama wins"


def test_route_critique_returns_unavailable_when_all_fail():
    fake_registry = {
        "ollama": _fake_provider(available=False),
        "claude": _fake_provider(available=False),
    }
    with patch.dict(PROVIDERS, fake_registry, clear=True):
        result = route_critique(SONGS, providers=["ollama", "claude"])
    assert result.available is False


def test_route_critique_defaults_to_env_var(monkeypatch):
    monkeypatch.setenv("AAMATI_CRITIC_PROVIDERS", "claude")
    fake_registry = {"claude": _fake_provider(available=True, preferred_index=0, critique_text="ok")}
    with patch.dict(PROVIDERS, fake_registry, clear=True):
        result = route_critique(SONGS)
    assert result.available is True


def test_route_critique_skips_unknown_provider_name():
    fake_registry = {"claude": _fake_provider(available=True, preferred_index=0, critique_text="ok")}
    with patch.dict(PROVIDERS, fake_registry, clear=True):
        result = route_critique(SONGS, providers=["not_a_real_provider", "claude"])
    assert result.available is True
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `pytest tests/aamati_ml/test_critic_router.py -v`
Expected: FAIL with `ModuleNotFoundError`

- [ ] **Step 3: Implement `critic_router.py`**

```python
# aamati_ml/src/core/critic_router.py
"""Routes a song comparison to the first available critic provider.

Tries providers in order (default: local Ollama first, then Claude) and
returns the first CriticVerdict with available=True. If every provider
fails, returns the last (unavailable) verdict -- compare_songs.py's
existing deterministic mix-quality-score fallback takes over from there.
"""

import os
import sys

from .llm_critic import CriticVerdict, critique as claude_critique
from .model_providers import ollama_critique, openai_critique, gemini_critique

PROVIDERS = {
    "ollama": ollama_critique,
    "claude": claude_critique,
    "openai": openai_critique,
    "gemini": gemini_critique,
}

_DEFAULT_PROVIDER_ORDER = ["ollama", "claude"]


def _resolve_providers(providers) -> list:
    if providers is not None:
        return providers
    env_value = os.environ.get("AAMATI_CRITIC_PROVIDERS")
    if env_value:
        return [name.strip() for name in env_value.split(",") if name.strip()]
    return list(_DEFAULT_PROVIDER_ORDER)


def route_critique(songs: list, providers: list = None) -> CriticVerdict:
    provider_names = _resolve_providers(providers)
    last_verdict = CriticVerdict(preferred_index=None, critique="", available=False)

    for name in provider_names:
        provider_fn = PROVIDERS.get(name)
        if provider_fn is None:
            print(f"Unknown critic provider '{name}', skipping.", file=sys.stderr)
            continue
        verdict = provider_fn(songs)
        last_verdict = verdict
        if verdict.available:
            return verdict

    return last_verdict
```

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_critic_router.py -v`
Expected: PASS (5 tests)

- [ ] **Step 5: Commit**

```bash
git add aamati_ml/src/core/critic_router.py tests/aamati_ml/test_critic_router.py
git commit -m "feat(ml): Add critic router trying providers in configurable order"
```

---

### Task 4: Wire router into `compare_songs.py`

**Files:**
- Modify: `aamati_ml/compare_songs.py`
- Modify: `tests/aamati_ml/test_compare_songs.py`

**Interfaces:**
- Consumes: `critic_router.route_critique(songs, providers=None) -> CriticVerdict`.
- Produces: `compare(paths: list, log_path: str = ..., providers: list = None) -> dict`
  (adds the `providers` parameter; return shape unchanged from Phase 1).
  `main()` adds a `--provider` CLI arg (comma-separated string, split into a
  list before passing to `compare()`).

- [ ] **Step 1: Update the existing tests to patch the router instead of the old critique import**

Edit `tests/aamati_ml/test_compare_songs.py`: replace
`@patch("aamati_ml.compare_songs.critique")` with
`@patch("aamati_ml.compare_songs.route_critique")` on all three existing
test functions (`test_compare_uses_llm_verdict_when_available`,
`test_compare_falls_back_to_score_when_llm_unavailable`,
`test_compare_logs_the_judgment`), and rename the corresponding mock
parameter from `mock_critique` to `mock_route_critique` for clarity. The
test bodies and assertions stay the same otherwise. Then add:

```python
@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_passes_providers_through_to_router(mock_extract, mock_route_critique, mock_log_cls):
    mock_extract.return_value = FAKE_FEATURES
    mock_route_critique.return_value = CriticVerdict(preferred_index=0, critique="ok", available=True)
    mock_log_cls.return_value = MagicMock()

    compare(["a.wav", "b.wav"], providers=["ollama", "claude"])

    call_args = mock_route_critique.call_args
    assert call_args.kwargs.get("providers") == ["ollama", "claude"] or call_args.args[1] == ["ollama", "claude"]
```

- [ ] **Step 2: Run test to verify it fails**

Run: `pytest tests/aamati_ml/test_compare_songs.py -v`
Expected: FAIL — `aamati_ml.compare_songs.route_critique` does not exist yet, and `compare()` doesn't accept `providers`.

- [ ] **Step 3: Update `compare_songs.py`**

Replace the import line:

```python
from aamati_ml.src.core.llm_critic import critique
```

with:

```python
from aamati_ml.src.core.critic_router import route_critique
```

Update `compare()`'s signature and body (replace the existing
`verdict = critique(...)` line):

```python
def compare(paths: list, log_path: str = _DEFAULT_LOG_PATH, providers: list = None) -> dict:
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

    verdict = route_critique(
        [{"path": s["path"], "features": s["features"]} for s in songs], providers=providers
    )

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
```

Update `main()` to add the `--provider` flag and pass it through:

```python
def main():
    parser = argparse.ArgumentParser(description="Compare songs and pick the best-sounding one.")
    parser.add_argument("paths", nargs="+", help="Paths to WAV/MP3 files to compare")
    parser.add_argument(
        "--provider",
        default=None,
        help="Comma-separated critic provider order, e.g. 'ollama,claude'. Defaults to AAMATI_CRITIC_PROVIDERS env or 'ollama,claude'.",
    )
    args = parser.parse_args()

    providers = args.provider.split(",") if args.provider else None
    result = compare(args.paths, providers=providers)
    # ... rest of main() unchanged (printing) ...
```

(Keep the rest of `main()`'s printing logic exactly as it already is in the
file — only the provider-flag parsing and the `compare()` call change.)

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_compare_songs.py -v`
Expected: PASS (4 tests)

- [ ] **Step 5: Run the full suite so far to confirm no regressions**

Run: `pytest tests/aamati_ml/ -v`
Expected: all tests pass (existing 26 + new from Tasks 2-4)

- [ ] **Step 6: Commit**

```bash
git add aamati_ml/compare_songs.py tests/aamati_ml/test_compare_songs.py
git commit -m "feat(ml): Wire critic router into compare_songs CLI with --provider flag"
```

---

### Task 5: Blend deterministic score into reward-model target

**Files:**
- Modify: `aamati_ml/src/models/reward_model.py`
- Modify: `tests/aamati_ml/test_reward_model.py`

**Interfaces:**
- Consumes: `mix_quality_scorer.score(features: dict) -> ScoreResult` (Phase
  1, `ScoreResult.overall` is 0-100).
- Produces: `RewardModel.train()`'s target per song becomes
  `0.5 * (score(features).overall / 100.0) + 0.5 * preference_binary`
  instead of pure `preference_binary`. Public interface (`train`, `predict`,
  `save`, `load`) is unchanged.

- [ ] **Step 1: Add a failing test for the blended target**

Add to `tests/aamati_ml/test_reward_model.py`:

```python
def test_reward_model_prefers_clean_mix_even_when_both_logged_as_preferred(tmp_path):
    """A clean mix should score higher than a clipped mix even if the
    judgment log happened to mark the clipped one as 'preferred' -- the
    deterministic score is blended into the target, not just the binary
    preference label."""
    log_path = tmp_path / "judgments.jsonl"
    clean = {k: 0.0 for k in FEATURE_KEYS}
    clean["integrated_lufs"] = -14.0
    clean["clipping_ratio"] = 0.0
    clean["crest_factor_db"] = 12.0
    clipped = {k: 0.0 for k in FEATURE_KEYS}
    clipped["integrated_lufs"] = -14.0
    clipped["clipping_ratio"] = 0.3
    clipped["crest_factor_db"] = 2.0

    with open(log_path, "w", encoding="utf-8") as f:
        for i in range(25):
            entry = {
                "songs": [{"path": "clipped.wav", "features": clipped}, {"path": "clean.wav", "features": clean}],
                "preferred_index": 0,
                "critique": "preferred the clipped one this time",
                "timestamp": str(i),
            }
            f.write(json.dumps(entry) + "\n")

    model = RewardModel()
    model.train(str(log_path), min_entries=20)

    assert model.predict(clean) > model.predict(clipped)
```

(Add `from aamati_ml.src.core.mix_quality_scorer import score as _score_features`
only if needed for the test itself — the test above only needs `FEATURE_KEYS`,
already imported at the top of the existing test file.)

- [ ] **Step 2: Run test to verify it fails**

Run: `pytest tests/aamati_ml/test_reward_model.py -v`
Expected: FAIL — with the old pure-binary target, both songs alternate
being labeled 1.0/0.0 per-entry in a way that doesn't correlate with mix
quality, so `clean` and `clipped` predictions are statistically close /
`clipped` can predict higher.

- [ ] **Step 3: Update `reward_model.py`'s `train()`**

Replace the existing `for entry in entries: ... y.append(1.0 if i == preferred else 0.0)`
loop body with:

```python
from ..core.mix_quality_scorer import score as _score_features

# ... inside train(), replacing the existing X, y build loop:
        X, y = [], []
        for entry in entries:
            preferred = entry["preferred_index"]
            for i, song in enumerate(entry["songs"]):
                features = song["features"]
                preference_binary = 1.0 if i == preferred else 0.0
                deterministic_score = _score_features(features).overall / 100.0
                blended_target = 0.5 * deterministic_score + 0.5 * preference_binary
                X.append(_vectorize(features))
                y.append(blended_target)
```

Add the import `from ..core.mix_quality_scorer import score as _score_features`
near the top of the file alongside the existing `from ..core.judgment_log
import JudgmentLog` import.

- [ ] **Step 4: Run tests to verify they pass**

Run: `pytest tests/aamati_ml/test_reward_model.py -v`
Expected: PASS (4 tests, including the new one)

- [ ] **Step 5: Run the full suite to confirm no regressions**

Run: `pytest tests/aamati_ml/ -v`
Expected: all tests pass

- [ ] **Step 6: Commit**

```bash
git add aamati_ml/src/models/reward_model.py tests/aamati_ml/test_reward_model.py
git commit -m "feat(ml): Blend deterministic mix-quality score into reward model target"
```

---

### Task 6: Documentation

**Files:**
- Modify: `docs/COMMANDS.md`

**Interfaces:**
- No code interfaces — documents Tasks 1-5's new env vars and CLI flag.

- [ ] **Step 1: Extend the existing "Song Comparison / AI Critic" section in `docs/COMMANDS.md`**

Insert after the existing `ANTHROPIC_API_KEY` paragraph in that section:

```markdown
By default, Aamati tries a local Ollama model first, then falls back to
Claude if Ollama is unavailable. Override the order (or add OpenAI/Gemini)
with:

\`\`\`bash
# One-off override
python3 aamati_ml/compare_songs.py song_a.wav song_b.wav --provider claude,openai

# Persistent override
export AAMATI_CRITIC_PROVIDERS=ollama,claude,openai,gemini
\`\`\`

Relevant environment variables per provider:
- `OLLAMA_BASE_URL` (default `http://localhost:11434`), `OLLAMA_MODEL` (default `llama3.1`)
- `ANTHROPIC_API_KEY` (Claude)
- `OPENAI_API_KEY` (OpenAI)
- `GOOGLE_API_KEY` (Gemini)

Every provider degrades gracefully if its server/SDK/key is unavailable —
comparison always falls back to the deterministic mix-quality score if no
configured provider succeeds.
```

- [ ] **Step 2: Commit**

```bash
git add docs/COMMANDS.md
git commit -m "docs: Document multi-provider critic router configuration"
```

---

## Self-Review Notes

- **Spec coverage:** All items from the Phase 2 spec (provider abstraction,
  Ollama/OpenAI/Gemini functions, router with configurable order, CLI wiring,
  blended reward-model target, docs) map to Tasks 1-6.
- **Placeholder scan:** No TBD/TODO; every step has runnable code.
- **Type consistency:** All provider functions return the same
  `CriticVerdict` dataclass imported from `llm_critic.py` (not redefined),
  keeping `compare_songs.py` and `critic_router.py` type-compatible with
  Phase 1's existing code without any refactor of already-shipped, reviewed
  Claude-provider logic.
