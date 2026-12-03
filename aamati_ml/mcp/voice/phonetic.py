"""Lightweight grapheme / consonant-skeleton tokens for offline phonetic distance."""

from __future__ import annotations

import re
from difflib import SequenceMatcher

_VOWELS = set("aeiouy")
_TOKEN = re.compile(r"[a-z0-9']+")


def normalize_text(text: str) -> str:
    return " ".join(_TOKEN.findall(text.lower()))


def grapheme_tokens(text: str) -> list[str]:
    return normalize_text(text).split()


def _consonant_skeleton(word: str) -> str:
    w = word.lower()
    out: list[str] = []
    prev = ""
    for ch in w:
        if ch in _VOWELS:
            prev = ""
            continue
        if not ch.isalpha():
            continue
        if ch != prev:
            out.append(ch)
            prev = ch
    return "".join(out) or w[:1]


def phonetic_tokens(text: str) -> list[str]:
    return [_consonant_skeleton(t) for t in grapheme_tokens(text)]


def token_sequence_ratio(a: str, b: str) -> float:
    ta = " ".join(grapheme_tokens(a))
    tb = " ".join(grapheme_tokens(b))
    if not ta and not tb:
        return 1.0
    if not ta or not tb:
        return 0.0
    return SequenceMatcher(None, ta, tb).ratio()


def phonetic_token_distance(a: str, b: str) -> float:
    """0 = identical skeleton stream, 1 = no overlap."""
    pa = phonetic_tokens(a)
    pb = phonetic_tokens(b)
    if not pa and not pb:
        return 0.0
    if not pa or not pb:
        return 1.0
    match = difflib_ratio(pa, pb)
    return _clamp01(1.0 - match)


def difflib_ratio(seq_a: list[str], seq_b: list[str]) -> float:
    return SequenceMatcher(None, " ".join(seq_a), " ".join(seq_b)).ratio()


def _clamp01(x: float) -> float:
    return max(0.0, min(1.0, x))