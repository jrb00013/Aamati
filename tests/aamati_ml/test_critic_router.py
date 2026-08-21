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


def test_route_critique_strips_whitespace_and_drops_empty_provider_names():
    fake_registry = {"claude": _fake_provider(available=True, preferred_index=0, critique_text="ok")}
    with patch.dict(PROVIDERS, fake_registry, clear=True):
        result = route_critique(SONGS, providers=["  claude  ", ""])
    assert result.available is True
    assert result.critique == "ok"
