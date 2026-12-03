"""Faster Whisper STT adapter."""

from __future__ import annotations

import os
from typing import Any, Protocol

_UNAVAILABLE = "faster-whisper is not installed"


class SpeechToText(Protocol):
    def transcribe(self, audio_path: str) -> dict[str, Any]: ...


class FasterWhisperSTT:
    def __init__(self, model_size: str | None = None) -> None:
        self.model_size = model_size or os.environ.get("AAMATI_WHISPER_MODEL", "base.en")
        self._model = None

    def available(self) -> bool:
        try:
            import faster_whisper  # noqa: F401
        except ImportError:
            return False
        return True

    def _load(self):
        if self._model is not None:
            return self._model
        from faster_whisper import WhisperModel

        self._model = WhisperModel(self.model_size, device="cpu", compute_type="int8")
        return self._model

    def transcribe(self, audio_path: str) -> dict[str, Any]:
        if not os.path.isfile(audio_path):
            return {"status": "error", "message": f"audio not found: {audio_path}"}
        if not self.available():
            return {"status": "unavailable", "message": _UNAVAILABLE, "backend": "faster-whisper"}

        try:
            model = self._load()
            segments, info = model.transcribe(audio_path, beam_size=1)
            text_parts = [seg.text.strip() for seg in segments]
            text = " ".join(p for p in text_parts if p)
            return {
                "status": "ok",
                "text": text,
                "language": getattr(info, "language", None),
                "model": self.model_size,
            }
        except Exception as exc:  # pragma: no cover
            return {"status": "unavailable", "message": str(exc), "backend": "faster-whisper"}


def whisper_available() -> bool:
    return FasterWhisperSTT().available()