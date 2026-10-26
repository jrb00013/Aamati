"""RLAIF mood auto-labeler.

Labels songs into Aamati's 10 mood classes using (in order):
1. A learned MoodLabelModel student (self-learning from prior AI labels)
2. An AI teacher (LLM via Ollama/Claude/OpenAI/Gemini) — classic RLAIF
3. A deterministic heuristic from the original training pipeline features

Never raises on provider failure; always returns a MoodLabel so the music
analysis path keeps moving like a music AI bot.
"""

from __future__ import annotations

import json
import os
import sys
from dataclasses import dataclass
from typing import Optional

from ..utils.mood_mappings import MOOD_FEATURE_MAP

MOODS = list(MOOD_FEATURE_MAP.keys())

_LABEL_SYSTEM_PROMPT = (
    "You are Aamati, a music AI that classifies songs into mood labels. "
    "You receive numeric features from Aamati's analysis pipeline (mix quality, "
    "tempo/key/mode, and/or groove features from the original MIDI pipeline). "
    "Choose the best primary_mood and secondary_mood from this exact list: "
    + ", ".join(MOODS)
    + ". Respond with ONLY a JSON object: "
    '{"primary_mood": <str>, "secondary_mood": <str>, "confidence": <float 0-1>}.'
)


@dataclass
class MoodLabel:
    primary: str
    secondary: str
    confidence: float
    source: str  # "learned" | "rlaif" | "heuristic"
    reason: str = ""


def heuristic_mood_from_features(features: dict) -> MoodLabel:
    """Deterministic fallback — mirrors TrainingPipeline._auto_assign_mood,
    extended to also read audio emotional features when present.

    `reason` states which rule fired so a headless preview can explain the
    label without loading a model.
    """
    tempo = features.get("tempo", features.get("tempo_bpm", 120))
    try:
        tempo = float(tempo)
    except (TypeError, ValueError):
        tempo = 120.0

    density = float(features.get("density", 0) or 0)
    energy = float(features.get("energy", 0) or 0)
    dynamic_range = float(features.get("dynamic_range", 50) or 50)
    mode = str(features.get("mode", "")).lower()
    emotional = str(features.get("emotional_character", "")).lower()

    if tempo < 80 and density < 10:
        mood = "chill"
        why = (
            f"tempo {tempo:.1f} BPM is under 80 and density "
            f"{density:.2f} notes/sec is under 10"
        )
    elif tempo > 150 and density > 20:
        mood = "energetic"
        why = (
            f"tempo {tempo:.1f} BPM is over 150 and density "
            f"{density:.2f} notes/sec is over 20"
        )
    elif tempo > 200:
        mood = "frantic"
        why = f"tempo {tempo:.1f} BPM is over 200"
    elif energy > 12:
        mood = "gritty"
        why = f"energy {energy:.1f} is over 12"
    elif dynamic_range < 30:
        mood = "dreamy"
        why = f"dynamic range {dynamic_range:.1f} is under 30"
    elif "somber" in emotional or (mode == "minor" and tempo < 100):
        mood = "ominous"
        if "somber" in emotional:
            why = f"emotional character '{emotional}' reads as somber"
        else:
            why = f"mode is minor and tempo {tempo:.1f} BPM is under 100"
    elif "uplifting" in emotional or (mode == "major" and tempo >= 110):
        mood = "uplifting"
        if "uplifting" in emotional:
            why = f"emotional character '{emotional}' reads as uplifting"
        else:
            why = f"mode is major and tempo {tempo:.1f} BPM is at least 110"
    elif "romantic" in emotional:
        mood = "romantic"
        why = f"emotional character '{emotional}' reads as romantic"
    else:
        mood = "focused"
        why = (
            f"tempo {tempo:.1f} BPM, density {density:.2f} notes/sec, "
            f"energy {energy:.1f}, and dynamic range {dynamic_range:.1f} "
            "do not match a more specific rule"
        )

    if mood not in MOODS:
        mood = "focused"
        why = f"unrecognized heuristic result was coerced to focused ({why})"
    reason = f"Offline heuristic: {why}, so the label is {mood}."
    return MoodLabel(
        primary=mood,
        secondary=mood,
        confidence=0.45,
        source="heuristic",
        reason=reason,
    )


def _normalize_mood(value: str) -> Optional[str]:
    if not isinstance(value, str):
        return None
    cleaned = value.strip().lower()
    return cleaned if cleaned in MOODS else None


def _parse_label_response(text: str) -> Optional[MoodLabel]:
    try:
        # Tolerate fenced JSON or trailing prose from local models.
        start = text.find("{")
        end = text.rfind("}")
        if start < 0 or end < start:
            return None
        parsed = json.loads(text[start : end + 1])
        primary = _normalize_mood(parsed.get("primary_mood", ""))
        secondary = _normalize_mood(parsed.get("secondary_mood", "")) or primary
        if primary is None:
            return None
        confidence = float(parsed.get("confidence", 0.7))
        confidence = max(0.0, min(1.0, confidence))
        return MoodLabel(
            primary=primary,
            secondary=secondary,
            confidence=confidence,
            source="rlaif",
        )
    except Exception:
        return None


def _llm_label_ollama(features: dict) -> Optional[MoodLabel]:
    try:
        import httpx

        base_url = os.environ.get("OLLAMA_BASE_URL", "http://localhost:11434")
        model = os.environ.get("OLLAMA_MODEL", "llama3.1")
        prompt = f"{_LABEL_SYSTEM_PROMPT}\n\n{json.dumps({'features': features})}"
        with httpx.Client(timeout=30.0) as client:
            response = client.post(
                f"{base_url}/api/generate",
                json={"model": model, "prompt": prompt, "stream": False},
            )
        if response.status_code != 200:
            return None
        return _parse_label_response(response.json().get("response", ""))
    except Exception as exc:
        print(f"rlaif ollama label failed: {exc}", file=sys.stderr)
        return None


def _llm_label_claude(features: dict, client=None) -> Optional[MoodLabel]:
    if client is None:
        if not os.environ.get("ANTHROPIC_API_KEY"):
            return None
        try:
            import anthropic

            client = anthropic.Anthropic(api_key=os.environ.get("ANTHROPIC_API_KEY"))
        except Exception:
            return None
    try:
        response = client.messages.create(
            model="claude-sonnet-4-5",
            max_tokens=256,
            system=_LABEL_SYSTEM_PROMPT,
            messages=[{"role": "user", "content": json.dumps({"features": features})}],
            timeout=30.0,
        )
        return _parse_label_response(response.content[0].text)
    except Exception as exc:
        print(f"rlaif claude label failed: {exc}", file=sys.stderr)
        return None


def _llm_label_openai(features: dict) -> Optional[MoodLabel]:
    if not os.environ.get("OPENAI_API_KEY"):
        return None
    try:
        import openai

        client = openai.OpenAI(api_key=os.environ.get("OPENAI_API_KEY"))
        response = client.chat.completions.create(
            model="gpt-4o-mini",
            messages=[
                {"role": "system", "content": _LABEL_SYSTEM_PROMPT},
                {"role": "user", "content": json.dumps({"features": features})},
            ],
            timeout=30.0,
        )
        return _parse_label_response(response.choices[0].message.content)
    except Exception as exc:
        print(f"rlaif openai label failed: {exc}", file=sys.stderr)
        return None


_PROVIDER_FNS = {
    "ollama": _llm_label_ollama,
    "claude": _llm_label_claude,
    "openai": _llm_label_openai,
}


def _resolve_providers(providers: Optional[list]) -> list:
    if providers:
        return [name.strip() for name in providers if name and name.strip()]
    env_value = os.environ.get("AAMATI_CRITIC_PROVIDERS")
    if env_value:
        return [name.strip() for name in env_value.split(",") if name.strip()]
    return ["ollama", "claude"]


def _try_learned_model(features: dict, model_path: Optional[str]) -> Optional[MoodLabel]:
    if not model_path or not os.path.exists(model_path):
        return None
    try:
        from ..models.mood_label_model import MoodLabelModel

        model = MoodLabelModel.load(model_path)
        primary, confidence = model.predict(features)
        if primary not in MOODS:
            return None
        return MoodLabel(
            primary=primary,
            secondary=primary,
            confidence=float(confidence),
            source="learned",
        )
    except Exception as exc:
        print(f"learned mood model unavailable: {exc}", file=sys.stderr)
        return None


def auto_label_mood(
    features: dict,
    providers: Optional[list] = None,
    model_path: Optional[str] = None,
    min_learned_confidence: float = 0.55,
) -> MoodLabel:
    """Label one song. Prefer learned student → RLAIF teacher → heuristic."""
    learned = _try_learned_model(features, model_path)
    if learned is not None and learned.confidence >= min_learned_confidence:
        return learned

    for name in _resolve_providers(providers):
        fn = _PROVIDER_FNS.get(name)
        if fn is None:
            continue
        label = fn(features)
        if label is not None:
            return label

    # Soft fallback: use a weak learned prediction if we have one below threshold.
    if learned is not None:
        return learned

    return heuristic_mood_from_features(features)
