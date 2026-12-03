"""Kokoro-onnx TTS (Pipecat-compatible engine path)."""

from __future__ import annotations

import os
import tempfile
import wave
from pathlib import Path
from typing import Any

_UNAVAILABLE = "kokoro-onnx is not installed or model weights are missing"


def kokoro_available() -> bool:
    try:
        import kokoro_onnx  # noqa: F401
    except ImportError:
        return False
    return True


def speak(text: str, output_path: str | None = None, voice: str | None = None) -> dict[str, Any]:
    if not text.strip():
        return {"status": "error", "message": "empty text"}

    if not kokoro_available():
        return {"status": "unavailable", "message": _UNAVAILABLE, "backend": "kokoro-onnx"}

    try:
        from kokoro_onnx import Kokoro
    except ImportError:
        return {"status": "unavailable", "message": _UNAVAILABLE, "backend": "kokoro-onnx"}

    out = output_path
    if not out:
        fd, out = tempfile.mkstemp(suffix=".wav", prefix="aamati_tts_")
        os.close(fd)

    try:
        model = Kokoro()
        voice_id = voice or os.environ.get("AAMATI_KOKORO_VOICE", "af_heart")
        samples, sample_rate = model.create(text, voice=voice_id)
        _write_wav(out, samples, sample_rate)
        return {
            "status": "ok",
            "path": str(Path(out).resolve()),
            "sample_rate": int(sample_rate),
            "voice": voice_id,
        }
    except Exception as exc:  # pragma: no cover - hardware/model specific
        return {"status": "unavailable", "message": str(exc), "backend": "kokoro-onnx"}


def _write_wav(path: str, samples, sample_rate: int) -> None:
    import numpy as np

    arr = np.asarray(samples, dtype=np.float32)
    arr = np.clip(arr, -1.0, 1.0)
    pcm = (arr * 32767.0).astype(np.int16)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(int(sample_rate))
        wf.writeframes(pcm.tobytes())