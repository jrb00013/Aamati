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
        return [name.strip() for name in providers if name.strip()]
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
