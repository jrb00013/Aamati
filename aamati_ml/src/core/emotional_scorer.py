"""Heuristic emotional-character classification from tempo and mode.

This is an explicit, documented lookup table, not a learned model --
scoped deliberately so it's simple to test and reason about. A future
phase could replace this with a trained classifier if the heuristic
proves too coarse.
"""

_SLOW_MAX_BPM = 90.0
_MEDIUM_MAX_BPM = 140.0

_TABLE = {
    ("slow", "major"): {
        "label": "reflective/gentle",
        "descriptor": "A slow, major-key feel that reads as gentle and reflective rather than sad.",
    },
    ("slow", "minor"): {
        "label": "somber/melancholic",
        "descriptor": "A slow, minor-key feel that leans somber and melancholic.",
    },
    ("medium", "major"): {
        "label": "warm/content",
        "descriptor": "A mid-tempo, major-key feel that reads as warm and content.",
    },
    ("medium", "minor"): {
        "label": "tense/brooding",
        "descriptor": "A mid-tempo, minor-key feel that reads as tense and brooding.",
    },
    ("fast", "major"): {
        "label": "uplifting/energetic",
        "descriptor": "A fast, major-key feel that reads as uplifting and energetic.",
    },
    ("fast", "minor"): {
        "label": "intense/frantic",
        "descriptor": "A fast, minor-key feel that reads as intense and frantic.",
    },
}

_UNKNOWN_RESULT = {
    "label": "indeterminate",
    "descriptor": "Emotional character could not be determined.",
}


def _tempo_band(tempo_bpm: float) -> str:
    if tempo_bpm < _SLOW_MAX_BPM:
        return "slow"
    if tempo_bpm < _MEDIUM_MAX_BPM:
        return "medium"
    return "fast"


def classify_emotional_character(tempo_bpm: float, mode: str) -> dict:
    if mode not in ("major", "minor") or tempo_bpm <= 0.0:
        return dict(_UNKNOWN_RESULT)
    band = _tempo_band(tempo_bpm)
    return dict(_TABLE[(band, mode)])
