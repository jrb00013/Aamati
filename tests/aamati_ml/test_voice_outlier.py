import json

from aamati_ml.mcp.voice.outlier import evaluate_voice_outlier


class FakeSTT:
    def __init__(self, mapping: dict[str, str]):
        self.mapping = mapping

    def transcribe(self, audio_path: str) -> dict:
        if audio_path not in self.mapping:
            return {"status": "error", "message": "missing"}
        return {"status": "ok", "text": self.mapping[audio_path]}


def test_outlier_ok_with_hash_embeddings(tmp_path):
    repeat = tmp_path / "repeat.wav"
    repeat.write_bytes(b"RIFF")
    stt = FakeSTT({str(repeat): "midnight ledger i balance the pain in the margins"})
    ref = "Midnight ledger, I balance the pain in the margins"

    report = evaluate_voice_outlier(
        repeat_audio=str(repeat),
        reference_text=ref,
        embedding_backend="hash",
        stt=stt,
    )
    assert report["status"] == "ok"
    assert report["embedding_similarity"] > 0.6
    assert report["outlier_score"] < 0.5


def test_outlier_requires_reference():
    report = evaluate_voice_outlier(
        repeat_audio="/tmp/x.wav",
        stt=FakeSTT({"/tmp/x.wav": "hello"}),
    )
    assert report["status"] == "error"