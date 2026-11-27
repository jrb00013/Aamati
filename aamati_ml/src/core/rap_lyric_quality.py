"""Deterministic rap / vocal lyric quality scoring (network-free).

Scores transcript text for craft signals a writing coach would flag on AI or
draft bars: cringe clichés, filler density, rhyme craft, syllable rhythm,
intelligibility of the transcription (proxy for mumbled / mashed delivery),
and originality of lexicon. Finetunable weights live in
`rap_lyric_finetune.py` (preference log → weight update).
"""

from __future__ import annotations

import math
import re
from collections import Counter
from dataclasses import asdict, dataclass, field
from typing import Any

_TOKEN = re.compile(r"[a-z0-9']+")
_VOWELS = set("aeiouy")

# Cheap end-rhyme families (last 2–3 letters) — not phonetic, but stable offline.
_CRINGE_PHRASES = (
    "let's get it",
    "lets get it",
    "play that shit",
    "no cap",
    "on god",
    "oh my god",
    "fr fr",
    "skrrt",
    "money xo",
    "brand new spaceship",  # forced metaphor unless earned
    "i am a mcfly",
    "motherfucking ass",
    "for the squad pussy",
    "fuck what shit",
    "yo i'm just getting back",
)

_FILLER = {
    "like",
    "uh",
    "um",
    "yo",
    "yeah",
    "ayy",
    "skrrt",
    "shit",
    "fuck",
    "fucking",
    "nigga",
    "bruh",
}

_GENERIC_FLEX = {
    "money",
    "haters",
    "bitches",
    "chains",
    "squad",
    "drip",
    "flex",
    "bands",
}


@dataclass
class LyricScoreResult:
    overall: float
    breakdown: dict[str, float] = field(default_factory=dict)
    features: dict[str, float] = field(default_factory=dict)
    flags: list[str] = field(default_factory=list)
    line_notes: list[dict[str, Any]] = field(default_factory=list)

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)


def _clamp(value: float, low: float = 0.0, high: float = 100.0) -> float:
    return max(low, min(high, value))


def _lines(text: str) -> list[str]:
    raw = []
    for line in text.splitlines():
        # strip optional [mm.s-mm.s] whisper prefixes
        line = re.sub(r"^\s*\[[^\]]+\]\s*", "", line).strip()
        if line:
            raw.append(line)
    if not raw and text.strip():
        raw = [text.strip()]
    return raw


def _tokens(line: str) -> list[str]:
    return _TOKEN.findall(line.lower())


def _syllables(word: str) -> int:
    w = word.lower().strip("'")
    if not w:
        return 0
    count = 0
    prev_v = False
    for ch in w:
        is_v = ch in _VOWELS
        if is_v and not prev_v:
            count += 1
        prev_v = is_v
    if w.endswith("e") and count > 1:
        count -= 1
    return max(1, count)


def _rhyme_key(word: str) -> str:
    w = re.sub(r"[^a-z]", "", word.lower())
    if len(w) < 2:
        return w
    return w[-3:] if len(w) >= 3 else w[-2:]


def extract_lyric_features(text: str) -> dict[str, float]:
    """Numeric features from a transcript (never needs audio)."""
    lines = _lines(text)
    all_toks: list[str] = []
    syl_per_line: list[int] = []
    end_keys: list[str] = []
    line_notes: list[dict[str, Any]] = []

    for i, line in enumerate(lines):
        toks = _tokens(line)
        all_toks.extend(toks)
        syl = sum(_syllables(t) for t in toks)
        syl_per_line.append(syl)
        end = _rhyme_key(toks[-1]) if toks else ""
        if end:
            end_keys.append(end)
        note = {"index": i, "text": line, "syllables": syl, "tokens": len(toks)}
        low = line.lower()
        hits = [p for p in _CRINGE_PHRASES if p in low]
        if hits:
            note["cringe"] = hits
        line_notes.append(note)

    n_lines = max(1, len(lines))
    n_toks = max(1, len(all_toks))
    uniq = len(set(all_toks))
    filler_n = sum(1 for t in all_toks if t in _FILLER)
    flex_n = sum(1 for t in all_toks if t in _GENERIC_FLEX)
    cringe_hits = sum(1 for n in line_notes if n.get("cringe"))

    # Rhyme density: fraction of consecutive end-words sharing a key
    rhyme_pairs = 0
    for a, b in zip(end_keys, end_keys[1:]):
        if a and a == b:
            rhyme_pairs += 1
    rhyme_density = rhyme_pairs / max(1, len(end_keys) - 1) if len(end_keys) > 1 else 0.0

    # Multisyllabic / internal: average unique end-keys vs lines (diversity of schemes)
    scheme_diversity = len(set(end_keys)) / max(1, len(end_keys))

    # Syllable rhythm: prefer stable but not robotic (std in a band)
    if len(syl_per_line) >= 2:
        mean = sum(syl_per_line) / len(syl_per_line)
        var = sum((s - mean) ** 2 for s in syl_per_line) / len(syl_per_line)
        syl_std = math.sqrt(var)
    else:
        mean = float(syl_per_line[0]) if syl_per_line else 0.0
        syl_std = 0.0

    # Intelligibility proxy: very short / fragment lines after ASR → muddy vocal
    short_lines = sum(1 for n in line_notes if n["tokens"] <= 2)
    fragment_ratio = short_lines / n_lines

    # Dead air / repetition: same line repeated
    counts = Counter(l.lower() for l in lines)
    repeat_ratio = sum(c - 1 for c in counts.values() if c > 1) / n_lines

    return {
        "line_count": float(n_lines),
        "token_count": float(n_toks),
        "type_token_ratio": uniq / n_toks,
        "filler_ratio": filler_n / n_toks,
        "flex_ratio": flex_n / n_toks,
        "cringe_line_ratio": cringe_hits / n_lines,
        "rhyme_density": rhyme_density,
        "scheme_diversity": scheme_diversity,
        "mean_syllables": mean,
        "syllable_std": syl_std,
        "fragment_ratio": fragment_ratio,
        "repeat_ratio": repeat_ratio,
        "_line_notes": line_notes,  # stripped before scoring math if needed
    }


DEFAULT_WEIGHTS: dict[str, float] = {
    "craft": 1.0,  # rhyme + scheme + syllable craft
    "clarity": 1.0,  # low fragments / repeats
    "freshness": 1.0,  # TTR, low flex/filler
    "anti_cringe": 1.2,  # penalize cliché hard
}


def _score_craft(f: dict[str, float]) -> float:
    # Want some rhyme (0.15–0.55), diversity not 0 or 1-only spam, syllable_std 1–4
    rhyme = f["rhyme_density"]
    rhyme_score = 100.0 - abs(rhyme - 0.35) * 180.0
    div = f["scheme_diversity"]
    div_score = 100.0 - abs(div - 0.55) * 120.0
    std = f["syllable_std"]
    if std < 0.5:
        syl_score = 40.0  # robotic
    elif std > 8.0:
        syl_score = 45.0  # chaotic / ASR mess
    else:
        syl_score = _clamp(55.0 + (4.0 - abs(std - 2.5)) * 10.0)
    mean = f["mean_syllables"]
    mean_score = _clamp(100.0 - abs(mean - 9.0) * 6.0)  # ~bars of 8–12 syl
    return _clamp(0.35 * rhyme_score + 0.25 * div_score + 0.25 * syl_score + 0.15 * mean_score)


def _score_clarity(f: dict[str, float]) -> float:
    return _clamp(100.0 - f["fragment_ratio"] * 120.0 - f["repeat_ratio"] * 80.0)


def _score_freshness(f: dict[str, float]) -> float:
    ttr = f["type_token_ratio"]
    ttr_score = _clamp((ttr - 0.25) / 0.55 * 100.0)
    filler_pen = f["filler_ratio"] * 140.0
    flex_pen = f["flex_ratio"] * 100.0
    return _clamp(ttr_score - filler_pen - flex_pen)


def _score_anti_cringe(f: dict[str, float]) -> float:
    return _clamp(100.0 - f["cringe_line_ratio"] * 160.0)


def score(
    text_or_features: str | dict,
    *,
    weights: dict[str, float] | None = None,
) -> LyricScoreResult:
    """Score lyrics text or a precomputed feature dict."""
    if isinstance(text_or_features, str):
        features = extract_lyric_features(text_or_features)
    else:
        features = dict(text_or_features)
    line_notes = features.pop("_line_notes", []) if "_line_notes" in features else []
    # If notes missing but we have text path only via features, keep empty.

    w = {**DEFAULT_WEIGHTS, **(weights or {})}
    breakdown = {
        "craft": _score_craft(features),
        "clarity": _score_clarity(features),
        "freshness": _score_freshness(features),
        "anti_cringe": _score_anti_cringe(features),
    }
    total_w = sum(max(0.05, float(w[k])) for k in breakdown)
    overall = sum(breakdown[k] * max(0.05, float(w[k])) for k in breakdown) / total_w

    flags: list[str] = []
    if features.get("cringe_line_ratio", 0) > 0.08:
        flags.append("cringe_cliches")
    if features.get("filler_ratio", 0) > 0.12:
        flags.append("filler_heavy")
    if features.get("fragment_ratio", 0) > 0.25:
        flags.append("low_intelligibility_or_fragments")
    if features.get("rhyme_density", 0) < 0.08:
        flags.append("weak_rhyme")
    if features.get("repeat_ratio", 0) > 0.2:
        flags.append("repetitive")
    if breakdown["anti_cringe"] < 55:
        flags.append("needs_rewrite")

    # numeric-only features for logs / finetune
    numeric = {k: float(v) for k, v in features.items() if not k.startswith("_")}

    return LyricScoreResult(
        overall=_clamp(overall),
        breakdown={k: _clamp(v) for k, v in breakdown.items()},
        features=numeric,
        flags=flags,
        line_notes=line_notes if isinstance(line_notes, list) else [],
    )


def evaluate_and_flag(text: str, weights: dict[str, float] | None = None) -> dict[str, Any]:
    """Convenience: score + human-readable rewrite priorities."""
    result = score(text, weights=weights)
    priorities = []
    if "cringe_cliches" in result.flags:
        priorities.append("Rewrite cliché openers / flex lines; keep emotional spine.")
    if "low_intelligibility_or_fragments" in result.flags:
        priorities.append("Vocal delivery / ASR fragments — rewrite mashed lines for clear stress.")
    if "weak_rhyme" in result.flags:
        priorities.append("Tighten end-rhymes and internal echoes without forced proper nouns.")
    if "filler_heavy" in result.flags:
        priorities.append("Cut filler adlibs that don't land as hooks.")
    if "repetitive" in result.flags:
        priorities.append("Collapse repeated loops; earn every double.")
    out = result.to_dict()
    out["rewrite_priorities"] = priorities
    return out
