"""Additional critic backends (Ollama, OpenAI, Gemini) sharing the same
CriticVerdict contract as the Claude provider in llm_critic.py.

Every function here degrades to CriticVerdict(available=False) on any
failure -- missing SDK, unreachable server, missing API key, malformed
response -- and never raises. Only extracted numeric features are ever
sent, never raw audio.
"""

import json
import os
from typing import Optional

from .llm_critic import CriticVerdict

_SYSTEM_PROMPT = (
    "You are Aamati, an AI music critic with sharp, honest taste. You are "
    "given numeric mix-quality features for two or more songs (never the "
    "raw audio). Decide which song sounds best from a production/mix-quality "
    "standpoint and explain why in 2-4 sentences. Respond with ONLY a JSON "
    "object: {\"preferred_index\": <int>, \"critique\": <string>}."
)


def _build_payload(songs: list) -> str:
    payload = [
        {"index": i, "features": song["features"]} for i, song in enumerate(songs)
    ]
    return json.dumps(payload)


def _parse_verdict(text: str, num_songs: int) -> Optional[dict]:
    try:
        parsed = json.loads(text)
        preferred_index = int(parsed["preferred_index"])
        if not (0 <= preferred_index < num_songs):
            return None
        return {"preferred_index": preferred_index, "critique": str(parsed["critique"])}
    except Exception:
        return None


def ollama_critique(songs: list, base_url: str = None, model: str = None, client=None) -> CriticVerdict:
    base_url = base_url or os.environ.get("OLLAMA_BASE_URL", "http://localhost:11434")
    model = model or os.environ.get("OLLAMA_MODEL", "llama3.1")

    try:
        if client is None:
            import httpx

            client = httpx.Client(timeout=30.0)

        prompt = f"{_SYSTEM_PROMPT}\n\n{_build_payload(songs)}"
        response = client.post(
            f"{base_url}/api/generate",
            json={"model": model, "prompt": prompt, "stream": False},
        )
        if getattr(response, "status_code", 200) != 200:
            return CriticVerdict(preferred_index=None, critique="", available=False)

        text = response.json()["response"]
        parsed = _parse_verdict(text, len(songs))
        if parsed is None:
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=parsed["preferred_index"], critique=parsed["critique"], available=True
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)


def openai_critique(songs: list, client=None) -> CriticVerdict:
    if client is None:
        if not os.environ.get("OPENAI_API_KEY"):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        try:
            import openai

            client = openai.OpenAI(api_key=os.environ.get("OPENAI_API_KEY"))
        except Exception:
            return CriticVerdict(preferred_index=None, critique="", available=False)

    try:
        response = client.chat.completions.create(
            model="gpt-4o-mini",
            messages=[
                {"role": "system", "content": _SYSTEM_PROMPT},
                {"role": "user", "content": _build_payload(songs)},
            ],
            timeout=30.0,
        )
        text = response.choices[0].message.content
        parsed = _parse_verdict(text, len(songs))
        if parsed is None:
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=parsed["preferred_index"], critique=parsed["critique"], available=True
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)


def gemini_critique(songs: list, client=None) -> CriticVerdict:
    if client is None:
        if not os.environ.get("GOOGLE_API_KEY"):
            return CriticVerdict(preferred_index=None, critique="", available=False)
        try:
            import google.generativeai as genai

            genai.configure(api_key=os.environ.get("GOOGLE_API_KEY"))
            client = genai.GenerativeModel("gemini-1.5-flash")
        except Exception:
            return CriticVerdict(preferred_index=None, critique="", available=False)

    try:
        prompt = f"{_SYSTEM_PROMPT}\n\n{_build_payload(songs)}"
        response = client.generate_content(prompt)
        parsed = _parse_verdict(response.text, len(songs))
        if parsed is None:
            return CriticVerdict(preferred_index=None, critique="", available=False)
        return CriticVerdict(
            preferred_index=parsed["preferred_index"], critique=parsed["critique"], available=True
        )
    except Exception:
        return CriticVerdict(preferred_index=None, critique="", available=False)
