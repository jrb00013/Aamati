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
