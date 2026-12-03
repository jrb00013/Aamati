import json
from unittest.mock import patch

from aamati_ml.mcp import server


def _loads(s: str) -> dict:
    return json.loads(s)


def test_score_lyrics_tool():
    payload = _loads(server.tool_score_lyrics("no cap flex money"))
    assert payload["status"] == "ok"


def test_tts_unavailable_without_engines():
    with (
        patch("aamati_ml.mcp.voice.tts.pipecat_kokoro_available", return_value=False),
        patch("aamati_ml.mcp.voice.tts.kokoro_onnx_available", return_value=False),
    ):
        payload = _loads(server.tool_tts_speak("hello"))
    assert payload["status"] == "unavailable"


def test_stt_unavailable_without_whisper(tmp_path):
    wav = tmp_path / "x.wav"
    wav.write_bytes(b"RIFF")
    with patch("aamati_ml.mcp.voice.stt.FasterWhisperSTT.available", return_value=False):
        payload = _loads(server.tool_stt_transcribe(str(wav)))
    assert payload["status"] == "unavailable"


def test_agentic_critique_text_only():
    payload = _loads(
        server.tool_agentic_critique(
            text="Midnight ledger, I balance the pain",
            reference_text="",
        )
    )
    assert payload["status"] == "ok"
    assert "stages" in payload


def test_voice_outlier_tool_with_mocks(tmp_path):
    repeat = tmp_path / "r.wav"
    repeat.write_bytes(b"x")

    class FakeSTT:
        def transcribe(self, audio_path: str):
            return {"status": "ok", "text": "midnight ledger balance pain"}

    with patch("aamati_ml.mcp.voice.outlier.FasterWhisperSTT", return_value=FakeSTT()):
        raw = server.tool_voice_outlier_evaluate(
            repeat_audio=str(repeat),
            reference_text="midnight ledger balance the pain",
            embedding_backend="hash",
        )
    payload = _loads(raw)
    assert payload["status"] == "ok"