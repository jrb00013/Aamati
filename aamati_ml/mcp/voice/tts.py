"""TTS: Pipecat Kokoro when available, else direct kokoro-onnx."""

from __future__ import annotations

import asyncio
import os
import tempfile
import wave
from pathlib import Path
from typing import Any

_UNAVAILABLE = "Pipecat Kokoro / kokoro-onnx is not installed or model weights are missing"

_BACKEND_PIPECAT = "pipecat-kokoro"
_BACKEND_ONNX = "kokoro-onnx"


class PipecatKokoroTTS:
    """Thin adapter: collect Pipecat KokoroTTSService streaming audio."""

    def __init__(self, voice_id: str) -> None:
        from pipecat.services.kokoro.tts import KokoroTTSService

        self._service = KokoroTTSService(settings=KokoroTTSService.Settings(voice=voice_id))
        self.voice_id = voice_id

    def synthesize(self, text: str):
        import numpy as np

        audio, sample_rate = asyncio.run(_collect_pipecat_audio(self._service, text))
        if not audio or sample_rate is None:
            raise RuntimeError("Pipecat Kokoro produced no audio")
        arr = np.frombuffer(audio, dtype=np.int16).astype(np.float32) / 32767.0
        return arr, int(sample_rate)

    def synthesize_pcm16(self, text: str) -> tuple[bytes, int]:
        audio, sample_rate = asyncio.run(_collect_pipecat_audio(self._service, text))
        if not audio or sample_rate is None:
            raise RuntimeError("Pipecat Kokoro produced no audio")
        return audio, sample_rate


def _create_pipecat_kokoro(voice_id: str) -> PipecatKokoroTTS:
    return PipecatKokoroTTS(voice_id)


def pipecat_kokoro_importable() -> bool:
    try:
        from pipecat.services.kokoro import tts as _  # noqa: F401
    except ImportError:
        return False
    return True


def pipecat_kokoro_available() -> bool:
    return pipecat_kokoro_importable()


def kokoro_onnx_available() -> bool:
    try:
        import kokoro_onnx  # noqa: F401
    except ImportError:
        return False
    return True


def kokoro_available() -> bool:
    """True when either Pipecat Kokoro or direct kokoro-onnx can be used."""
    return pipecat_kokoro_importable() or kokoro_onnx_available()


def speak(text: str, output_path: str | None = None, voice: str | None = None) -> dict[str, Any]:
    if not text.strip():
        return {"status": "error", "message": "empty text"}

    if not kokoro_available():
        return {"status": "unavailable", "message": _UNAVAILABLE, "backend": _BACKEND_ONNX}

    out = output_path
    if not out:
        fd, out = tempfile.mkstemp(suffix=".wav", prefix="aamati_tts_")
        os.close(fd)

    voice_id = voice or os.environ.get("AAMATI_KOKORO_VOICE", "af_heart")

    if pipecat_kokoro_importable():
        result = _speak_pipecat(text, out, voice_id)
        if result.get("status") == "ok":
            return result

    if kokoro_onnx_available():
        return _speak_kokoro_onnx(text, out, voice_id)

    return {"status": "unavailable", "message": _UNAVAILABLE, "backend": _BACKEND_ONNX}


def _speak_pipecat(text: str, out: str, voice_id: str) -> dict[str, Any]:
    try:
        adapter = _create_pipecat_kokoro(voice_id)
    except ImportError:
        return {"status": "unavailable", "message": _UNAVAILABLE, "backend": _BACKEND_PIPECAT}

    try:
        samples, sample_rate = adapter.synthesize(text)
        _write_wav(out, samples, sample_rate)
        return {
            "status": "ok",
            "path": str(Path(out).resolve()),
            "sample_rate": int(sample_rate),
            "voice": voice_id,
            "backend": _BACKEND_PIPECAT,
        }
    except Exception as exc:  # pragma: no cover - hardware/model specific
        return {"status": "unavailable", "message": str(exc), "backend": _BACKEND_PIPECAT}


async def _collect_pipecat_audio(service, text: str) -> tuple[bytes, int | None]:
    from pipecat.frames.frames import ErrorFrame, TTSAudioRawFrame

    chunks: list[bytes] = []
    sample_rate: int | None = None
    async for frame in service.run_tts(text, context_id="aamati_mcp"):
        if isinstance(frame, ErrorFrame):
            raise RuntimeError(frame.error)
        if isinstance(frame, TTSAudioRawFrame):
            chunks.append(frame.audio)
            sample_rate = frame.sample_rate
    return b"".join(chunks), sample_rate


def _speak_kokoro_onnx(text: str, out: str, voice_id: str) -> dict[str, Any]:
    try:
        from kokoro_onnx import Kokoro
    except ImportError:
        return {"status": "unavailable", "message": _UNAVAILABLE, "backend": _BACKEND_ONNX}

    try:
        model = Kokoro()
        samples, sample_rate = model.create(text, voice=voice_id)
        _write_wav(out, samples, sample_rate)
        return {
            "status": "ok",
            "path": str(Path(out).resolve()),
            "sample_rate": int(sample_rate),
            "voice": voice_id,
            "backend": _BACKEND_ONNX,
        }
    except Exception as exc:  # pragma: no cover - hardware/model specific
        return {"status": "unavailable", "message": str(exc), "backend": _BACKEND_ONNX}


def _write_wav_from_pcm16(path: str, pcm: bytes, sample_rate: int) -> None:
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(int(sample_rate))
        wf.writeframes(pcm)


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