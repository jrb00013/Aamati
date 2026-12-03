"""Thin wrappers around core Aamati scoring algorithms for MCP tools."""

from __future__ import annotations

import json
from typing import Any

from aamati_ml.preview_mood import preview_mood
from aamati_ml.src.core import rap_lyric_quality
from aamati_ml.src.core.audio_features import extract_audio_features
from aamati_ml.src.core.mix_quality_scorer import score as score_mix_features


def json_dumps(payload: dict[str, Any]) -> str:
    return json.dumps(payload, separators=(",", ":"))


def score_lyrics(text: str, weights: dict[str, float] | None = None) -> dict[str, Any]:
    if not text or not str(text).strip():
        return {"status": "error", "message": "text is required"}
    try:
        result = rap_lyric_quality.evaluate_and_flag(text, weights=weights)
        return {"status": "ok", "result": result}
    except Exception as exc:
        return {"status": "error", "message": str(exc)}


def score_mix(audio_path: str | None = None, features: dict | None = None) -> dict[str, Any]:
    try:
        if features is not None:
            feat = dict(features)
        elif audio_path:
            feat = extract_audio_features(audio_path)
        else:
            return {"status": "error", "message": "provide audio_path or features dict"}

        mix = score_mix_features(feat)
        return {
            "status": "ok",
            "features": feat,
            "result": {"overall": mix.overall, "breakdown": mix.breakdown},
        }
    except FileNotFoundError:
        return {"status": "error", "message": f"audio not found: {audio_path}"}
    except Exception as exc:
        return {"status": "error", "message": str(exc)}


def score_mood(midi_path: str) -> dict[str, Any]:
    if not midi_path:
        return {"status": "error", "message": "midi_path is required"}
    try:
        result = preview_mood(midi_path)
        return {"status": "ok", "result": result}
    except FileNotFoundError:
        return {"status": "error", "message": f"midi not found: {midi_path}"}
    except Exception as exc:
        return {"status": "error", "message": str(exc)}