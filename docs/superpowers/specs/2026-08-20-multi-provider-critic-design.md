# Multi-Provider Critic Router — Design (Phase 2)

Builds on `docs/superpowers/specs/2026-08-20-song-comparison-critic-design.md`
(Phase 1: mix-quality scorer + single Claude critic + judgment log + reward
model + manual DPO fine-tune). This phase generalizes the single hardcoded
Claude call into a provider-agnostic router with a local Ollama option, so
Aamati can critique songs for free/offline via a local model, with cloud
providers as configurable fallbacks — and folds Aamati's own deterministic
scoring algorithm into what the reward model learns toward, instead of
learning only from an external critic's binary preference.

## Goal

1. Support multiple interchangeable critic backends behind the existing
   `CriticVerdict` contract: local Ollama, Anthropic Claude (already shipped),
   OpenAI, Google Gemini.
2. Try them in a configurable order (`AAMATI_CRITIC_PROVIDERS` env var,
   default `ollama,claude`) — first provider that returns
   `available=True` wins; if all fail, the existing deterministic
   mix-quality-score fallback in `compare_songs.py` is unchanged and still
   applies.
3. Make Aamati's own deterministic mix-quality score part of the reward
   model's training target (blended with critic preference), so the reward
   model reflects Aamati's own algorithm, not purely an external LLM's taste.

## Non-goals

- No voting/ensembling across multiple providers' verdicts in a single
  comparison — only one active verdict per comparison (first success wins).
- No changes to `judgment_log.py`'s entry schema — the router's chosen
  provider's verdict is logged exactly as Phase 1 already logs critic
  verdicts today.
- No UI for selecting providers — CLI flag and env var only.

## Architecture

```
compare_songs.py
      │
      ▼
critic_router.route_critique(songs, providers=[...])
      │
      ├─ ollama_critique(songs)   (aamati_ml/src/core/model_providers.py)
      ├─ llm_critic.critique(songs)   (existing Claude provider, unchanged)
      ├─ openai_critique(songs)   (aamati_ml/src/core/model_providers.py)
      └─ gemini_critique(songs)   (aamati_ml/src/core/model_providers.py)
      │
      ▼
first CriticVerdict with available=True (or the last unavailable one)
```

Each provider function has the identical shape
`(songs: list, **kwargs) -> CriticVerdict` so the router can call them
uniformly. Every provider is independently network/SDK-optional: a missing
API key, an unreachable Ollama server, or a missing SDK package must
degrade to `CriticVerdict(available=False)`, never raise.

## Components

- `aamati_ml/src/core/model_providers.py` — new module:
  - `ollama_critique(songs, base_url=None, model=None, client=None) -> CriticVerdict`.
    Calls a local Ollama server's `/api/generate` (or `/api/chat`) endpoint
    over HTTP (via `httpx`, already a transitive dep of `anthropic`, and
    added directly to `requirements.txt` since it's used directly here).
    `base_url` defaults to `OLLAMA_BASE_URL` env or `http://localhost:11434`;
    `model` defaults to `OLLAMA_MODEL` env or `llama3.1`. Reuses the same
    features-only JSON prompt as the Claude provider. Degrades gracefully on
    connection error, non-200 response, or malformed JSON.
  - `openai_critique(songs, client=None) -> CriticVerdict`. Lazy-imports
    `openai`, reads `OPENAI_API_KEY`, same prompt/parse contract.
  - `gemini_critique(songs, client=None) -> CriticVerdict`. Lazy-imports
    `google.generativeai`, reads `GOOGLE_API_KEY`, same prompt/parse
    contract.
  - A shared `_parse_verdict(text, num_songs) -> Optional[dict]` helper
    (bounds-checks `preferred_index` exactly like the existing Claude
    provider already does) so all three providers apply the same parsing
    and validation rules.
- `aamati_ml/src/core/critic_router.py` — new module:
  - `PROVIDERS: dict[str, Callable]` mapping name → provider function
    (`"ollama"`, `"claude"`, `"openai"`, `"gemini"`), `"claude"` mapped to
    the existing `llm_critic.critique`.
  - `route_critique(songs, providers: Optional[list[str]] = None) -> CriticVerdict`.
    `providers` defaults to parsing `AAMATI_CRITIC_PROVIDERS` (comma-separated,
    default `"ollama,claude"`). Calls each in order, returns the first
    `available=True` verdict; if none succeed, returns the last provider's
    (unavailable) verdict so the caller still gets a `CriticVerdict` object.
- `aamati_ml/compare_songs.py` — modify: replace the direct `from
  aamati_ml.src.core.llm_critic import critique` call with
  `from aamati_ml.src.core.critic_router import route_critique`; add a
  `--provider` CLI flag (comma-separated) that overrides the env var for a
  single run, threaded through `compare(paths, providers=None)`.
- `aamati_ml/src/models/reward_model.py` — modify `train()`: instead of a
  purely binary preference label (1.0 for the preferred song, 0.0 for the
  rest), compute a blended target per song:
  `target = 0.5 * (mix_quality_scorer.score(features).overall / 100.0) + 0.5 * preference_binary`.
  This folds Aamati's own deterministic algorithm into what the regressor
  learns, per the design goal that "Aamati's own algorithm is a fine-tuning
  factor," not just the external critic's binary preference.

## Error handling

- Every provider function catches all exceptions internally exactly like
  the existing Claude provider (network errors, missing SDK, malformed
  JSON, out-of-range index) — never raises to the router.
- `route_critique` never raises — worst case, it returns the last
  `available=False` verdict, and `compare_songs.py`'s existing deterministic
  fallback (unchanged from Phase 1) takes over.
- Unknown provider names in `AAMATI_CRITIC_PROVIDERS`/`--provider` are
  skipped with a `stderr` warning, not a crash.

## Testing

- `model_providers.py`: each provider tested with a mocked HTTP/SDK client
  (`httpx` mocked via `unittest.mock` for Ollama; SDK clients mocked for
  OpenAI/Gemini exactly like the existing Claude provider's test pattern) —
  no live network calls, no real API keys needed in CI.
- `critic_router.py`: tested with monkeypatched `PROVIDERS` entries (fake
  provider functions) to verify ordering, first-success-wins, and
  all-unavailable fallback behavior, independent of any real provider's
  implementation.
- `reward_model.py`: existing tests updated/extended to assert the blended
  target changes with feature quality (a clean mix's target is higher than
  a clipped mix's target even when both were "preferred" in the log).

## New dependencies

Add to `requirements.txt`: `httpx`, `openai`, `google-generativeai`. All
three are optional-extras in spirit (each provider degrades gracefully if
its SDK isn't importable) but are added as hard requirements for now,
consistent with Phase 1's existing heavy-dep approach — a future pass could
split `requirements.txt` into core vs. optional-extras (already flagged as
a Phase 1 review recommendation, still deferred).
