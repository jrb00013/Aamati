"""Tempo and musical key/mode extraction via librosa.

Feeds the LLM critic's prompt with real signal-derived emotional context
(tempo, key, mode) instead of just mix-engineering metrics. Degrades
gracefully to a neutral "unknown" result on any analysis failure -- a
single song's tempo/key estimation failing must never crash a comparison.
"""

import numpy as np

_FALLBACK = {"tempo_bpm": 0.0, "key": "unknown", "mode": "unknown", "mode_confidence": 0.0}

_PITCH_CLASSES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

# Krumhansl-Schmuckler key profiles.
_MAJOR_PROFILE = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
_MINOR_PROFILE = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])


def _estimate_key_and_mode(chroma_mean: np.ndarray):
    best_score = -np.inf
    best_key, best_mode = "C", "major"
    for shift in range(12):
        major_rotated = np.roll(_MAJOR_PROFILE, shift)
        minor_rotated = np.roll(_MINOR_PROFILE, shift)
        major_corr = np.corrcoef(chroma_mean, major_rotated)[0, 1]
        minor_corr = np.corrcoef(chroma_mean, minor_rotated)[0, 1]
        if major_corr > best_score:
            best_score = major_corr
            best_key, best_mode = _PITCH_CLASSES[shift], "major"
        if minor_corr > best_score:
            best_score = minor_corr
            best_key, best_mode = _PITCH_CLASSES[shift], "minor"
    if not np.isfinite(best_score):
        return "unknown", "unknown", 0.0
    confidence = float(max(0.0, min(1.0, (best_score + 1.0) / 2.0)))
    return best_key, best_mode, confidence


def extract_emotional_features(path: str) -> dict:
    try:
        import librosa

        y, sr = librosa.load(path, sr=None, mono=True)
        if y.size == 0:
            return dict(_FALLBACK)

        tempo, _ = librosa.beat.beat_track(y=y, sr=sr)
        tempo_bpm = float(tempo) if np.isscalar(tempo) else float(tempo[0])

        chroma = librosa.feature.chroma_cqt(y=y, sr=sr)
        chroma_mean = chroma.mean(axis=1)
        if np.allclose(chroma_mean, 0.0) or chroma_mean.std() == 0:
            return {**_FALLBACK, "tempo_bpm": max(0.0, tempo_bpm)}

        key, mode, confidence = _estimate_key_and_mode(chroma_mean)
        return {
            "tempo_bpm": max(0.0, tempo_bpm),
            "key": key,
            "mode": mode,
            "mode_confidence": confidence,
        }
    except Exception:
        return dict(_FALLBACK)
