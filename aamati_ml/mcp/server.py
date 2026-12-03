#!/usr/bin/env python3
"""Stdio FastMCP server `aamati_mcp` — algorithms + local voice stack."""

from __future__ import annotations

import json
from typing import Any

from mcp.server.fastmcp import FastMCP

from aamati_ml.mcp import algorithm_bridge as bridge
from aamati_ml.mcp.voice import outlier as voice_outlier
from aamati_ml.mcp.voice import stt as voice_stt
from aamati_ml.mcp.voice import tts as voice_tts

mcp = FastMCP("aamati_mcp")


def _as_json(payload: dict[str, Any]) -> str:
    return json.dumps(payload, separators=(",", ":"))


# --- Tool implementations (callable from tests without MCP transport) ---


def tool_score_lyrics(text: str) -> str:
    return _as_json(bridge.score_lyrics(text))


def tool_score_mix(audio_path: str = "", features_json: str = "") -> str:
    features = None
    if features_json.strip():
        try:
            features = json.loads(features_json)
        except json.JSONDecodeError as exc:
            return _as_json({"status": "error", "message": f"invalid features_json: {exc}"})
    path = audio_path.strip() or None
    return _as_json(bridge.score_mix(audio_path=path, features=features))


def tool_preview_mood(midi_path: str) -> str:
    return _as_json(bridge.score_mood(midi_path))


def tool_tts_speak(text: str, output_path: str = "") -> str:
    return _as_json(voice_tts.speak(text, output_path=output_path or None))


def tool_stt_transcribe(audio_path: str) -> str:
    return _as_json(voice_stt.FasterWhisperSTT().transcribe(audio_path))


def tool_voice_outlier_evaluate(
    repeat_audio: str,
    reference_text: str = "",
    reference_audio: str = "",
    embedding_backend: str = "auto",
) -> str:
    return _as_json(
        voice_outlier.evaluate_voice_outlier(
            repeat_audio=repeat_audio,
            reference_text=reference_text or None,
            reference_audio=reference_audio or None,
            embedding_backend=embedding_backend,
        )
    )


def tool_agentic_critique(
    repeat_audio: str = "",
    text: str = "",
    reference_text: str = "",
    audio_path: str = "",
    midi_path: str = "",
) -> str:
    """STT (optional) → lyric score → optional mix/mood → voice outlier vs reference."""
    transcript = text.strip()
    stages: dict[str, Any] = {}

    if repeat_audio.strip():
        stt_result = voice_stt.FasterWhisperSTT().transcribe(repeat_audio)
        stages["stt"] = stt_result
        if stt_result.get("status") == "ok" and not transcript:
            transcript = stt_result.get("text", "")

    if not transcript:
        return _as_json({"status": "error", "message": "provide text or repeat_audio with STT"})

    lyric = bridge.score_lyrics(transcript)
    stages["lyrics"] = lyric

    if audio_path.strip():
        stages["mix"] = bridge.score_mix(audio_path=audio_path)
    if midi_path.strip():
        stages["mood"] = bridge.score_mood(midi_path)

    outlier_payload = None
    if reference_text.strip() and repeat_audio.strip():
        outlier_payload = voice_outlier.evaluate_voice_outlier(
            repeat_audio=repeat_audio,
            reference_text=reference_text,
            embedding_backend="hash",
        )
        stages["voice_outlier"] = outlier_payload

    return _as_json(
        {
            "status": "ok",
            "transcript": transcript,
            "stages": stages,
            "summary": _critique_summary(lyric, outlier_payload),
        }
    )


def _critique_summary(lyric: dict[str, Any], outlier: dict[str, Any] | None) -> list[str]:
    lines: list[str] = []
    if lyric.get("status") == "ok":
        result = lyric.get("result", {})
        overall = result.get("overall")
        if overall is not None:
            lines.append(f"Lyric overall: {overall:.1f}/100")
        for p in result.get("rewrite_priorities", [])[:3]:
            lines.append(p)
    if outlier and outlier.get("status") == "ok":
        lines.append(f"Voice outlier score: {outlier.get('outlier_score')} (lower is better)")
        lines.extend(outlier.get("coaching_notes", [])[:2])
    return lines


@mcp.tool()
def aamati_score_lyrics(text: str) -> str:
    """Score rap/vocal lyrics for craft, clarity, freshness, anti-cringe."""
    return tool_score_lyrics(text)


@mcp.tool()
def aamati_score_mix(audio_path: str = "", features_json: str = "") -> str:
    """Score mix quality from a WAV path or JSON feature dict."""
    return tool_score_mix(audio_path, features_json)


@mcp.tool()
def aamati_preview_mood(midi_path: str) -> str:
    """Offline MIDI mood preview (same heuristic as training pipeline)."""
    return tool_preview_mood(midi_path)


@mcp.tool()
def aamati_tts_speak(text: str, output_path: str = "") -> str:
    """Synthesize speech with local Kokoro-onnx; returns WAV path."""
    return tool_tts_speak(text, output_path)


@mcp.tool()
def aamati_stt_transcribe(audio_path: str) -> str:
    """Transcribe audio with Faster Whisper."""
    return tool_stt_transcribe(audio_path)


@mcp.tool()
def aamati_voice_outlier_evaluate(
    repeat_audio: str,
    reference_text: str = "",
    reference_audio: str = "",
    embedding_backend: str = "auto",
) -> str:
    """Listen/repeat evaluation: phonetic distance + embedding similarity + lyric flags."""
    return tool_voice_outlier_evaluate(
        repeat_audio, reference_text, reference_audio, embedding_backend
    )


@mcp.tool()
def aamati_agentic_critique(
    repeat_audio: str = "",
    text: str = "",
    reference_text: str = "",
    audio_path: str = "",
    midi_path: str = "",
) -> str:
    """Agentic pipeline: STT → lyrics → optional mix/mood → voice outlier."""
    return tool_agentic_critique(repeat_audio, text, reference_text, audio_path, midi_path)


def create_mcp_app() -> FastMCP:
    return mcp


def main() -> None:
    mcp.run(transport="stdio")


if __name__ == "__main__":
    main()