from unittest.mock import patch

from aamati_ml.mcp.voice import tts


def test_speak_prefers_pipecat_backend(tmp_path):
    out = tmp_path / "out.wav"
    pipecat_ok = {
        "status": "ok",
        "path": str(out),
        "sample_rate": 24000,
        "voice": "af_heart",
        "backend": "pipecat-kokoro",
    }

    with (
        patch("aamati_ml.mcp.voice.tts.pipecat_kokoro_available", return_value=True),
        patch("aamati_ml.mcp.voice.tts.kokoro_onnx_available", return_value=True),
        patch("aamati_ml.mcp.voice.tts._speak_pipecat", return_value=pipecat_ok) as pipecat_mock,
        patch("aamati_ml.mcp.voice.tts._speak_kokoro_onnx") as onnx_mock,
    ):
        payload = tts.speak("hello there", output_path=str(out))

    assert payload["status"] == "ok"
    assert payload["backend"] == "pipecat-kokoro"
    pipecat_mock.assert_called_once()
    onnx_mock.assert_not_called()


def test_kokoro_available_when_pipecat_importable():
    with (
        patch("aamati_ml.mcp.voice.tts.pipecat_kokoro_available", return_value=True),
        patch("aamati_ml.mcp.voice.tts.kokoro_onnx_available", return_value=False),
    ):
        assert tts.kokoro_available() is True


def test_speak_empty_text():
    payload = tts.speak("   ")
    assert payload["status"] == "error"