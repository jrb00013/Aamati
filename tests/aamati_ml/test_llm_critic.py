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


def test_critique_rejects_out_of_range_preferred_index():
    client = _mock_client_returning('{"preferred_index": 5, "critique": "ok"}')
    result = critique(SONGS, client=client)
    assert result.available is False
    assert result.preferred_index is None
