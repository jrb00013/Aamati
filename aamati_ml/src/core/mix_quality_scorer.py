"""Deterministic, network-free mix-quality scoring from audio features."""

from dataclasses import dataclass, field


@dataclass
class ScoreResult:
    overall: float
    breakdown: dict = field(default_factory=dict)


def _clamp(value: float, low: float = 0.0, high: float = 100.0) -> float:
    return max(low, min(high, value))


def _score_loudness(lufs: float) -> float:
    # Streaming targets cluster around -14 LUFS; penalize distance from it.
    distance = abs(lufs - (-14.0))
    return _clamp(100.0 - distance * 8.0)


def _score_clipping(clipping_ratio: float, true_peak_dbfs: float) -> float:
    penalty = clipping_ratio * 1000.0
    if true_peak_dbfs > -0.3:
        penalty += (true_peak_dbfs - (-0.3)) * 100.0
    return _clamp(100.0 - penalty)


def _score_spectral_balance(low: float, mid: float, high: float) -> float:
    target = 1.0 / 3.0
    deviation = abs(low - target) + abs(mid - target) + abs(high - target)
    return _clamp(100.0 - deviation * 150.0)


def _score_dynamic_range(crest_factor_db: float) -> float:
    # Healthy mixes usually sit around 8-16 dB crest factor.
    if crest_factor_db < 6.0:
        return _clamp((crest_factor_db / 6.0) * 60.0)
    if crest_factor_db > 20.0:
        return _clamp(100.0 - (crest_factor_db - 20.0) * 5.0)
    return _clamp(60.0 + (min(crest_factor_db, 16.0) - 6.0) * 4.0)


def _score_stereo_width(stereo_correlation: float) -> float:
    # Fully mono (1.0) or fully out-of-phase (-1.0) are both undesirable extremes.
    ideal_distance = abs(stereo_correlation - 0.3)
    return _clamp(100.0 - ideal_distance * 80.0)


def score(features: dict) -> ScoreResult:
    breakdown = {
        "loudness": _score_loudness(features["integrated_lufs"]),
        "clipping": _score_clipping(
            features["clipping_ratio"], features["true_peak_dbfs"]
        ),
        "spectral_balance": _score_spectral_balance(
            features["low_energy_ratio"],
            features["mid_energy_ratio"],
            features["high_energy_ratio"],
        ),
        "dynamic_range": _score_dynamic_range(features["crest_factor_db"]),
        "stereo_width": _score_stereo_width(features["stereo_correlation"]),
    }
    overall = sum(breakdown.values()) / len(breakdown)
    return ScoreResult(overall=overall, breakdown=breakdown)
