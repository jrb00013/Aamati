"""LLM-based music critic layer.

Sends only extracted numeric features for each song (never raw audio) to
the Claude API and asks for a written critique plus a preference verdict.
Always degrades gracefully to available=False on any failure so the CLI
(compare_songs.py) can fall back to the deterministic mix-quality score.
"""

import json
import os
from dataclasses import dataclass
from typing import Optional


@dataclass
class CriticVerdict:
    preferred_index: Optional[int]
    critique: str
    available: bool


_SYSTEM_PROMPT = (
    "You are Aamati, an AI music critic with sharp, honest taste and a real "
    "feel for emotional impact. You are given numeric mix-quality features "
    "for two or more songs (never the raw audio), which may also include "
    "tempo_bpm, key, mode ('major'/'minor'), mode_confidence, an "
    "emotional_character label, and RLAIF mood labels (primary_mood / "
    "secondary_mood from Aamati's original groove/mood pipeline). Weigh "
    "production/mix quality, emotional character, AND mood identity -- "
    "don't just measure levels; describe what kind of song it is and why it "
    "works or doesn't. Decide which song sounds best overall and explain "
    "why in 2-4 sentences. Respond with ONLY a JSON object: "
    "{\"preferred_index\": <int>, \"critique\": <string>}."
)


def _build_client():
    import anthropic

    return anthropic.Anthropic(api_key=os.environ.get("ANTHROPIC_API_KEY"))


def critique(songs: list, client=None) -> CriticVerdict:
    if client is None:
        if not os.environ.get("ANTHROPIC_API_KEY"):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        try:
            client = _build_client()
        except Exception:
            return CriticVerdict(preferred_index=None, critique="", available=False)

    payload = [
        {"index": i, "features": song["features"]} for i, song in enumerate(songs)
    ]

    try:
        response = client.messages.create(
            model="claude-sonnet-4-5",
            max_tokens=512,
            system=_SYSTEM_PROMPT,
            messages=[{"role": "user", "content": json.dumps(payload)}],
            timeout=30.0,
        )
        text = response.content[0].text
        parsed = json.loads(text)
        preferred_index = int(parsed["preferred_index"])
        if not (0 <= preferred_index < len(songs)):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=preferred_index,
            critique=str(parsed["critique"]),
            available=True,
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)
