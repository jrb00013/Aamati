import pytest
from aamati_ml.src.core.mix_quality_scorer import score, ScoreResult

GOOD_MIX = {
    "integrated_lufs": -14.0,
    "true_peak_dbfs": -1.0,
    "clipping_ratio": 0.0,
    "low_energy_ratio": 0.34,
    "mid_energy_ratio": 0.33,
    "high_energy_ratio": 0.33,
    "crest_factor_db": 12.0,
    "stereo_correlation": 0.3,
}

CLIPPED_MIX = {
    **GOOD_MIX,
    "clipping_ratio": 0.05,
    "true_peak_dbfs": 0.8,
    "crest_factor_db": 3.0,
}


def test_score_returns_score_result():
    result = score(GOOD_MIX)
    assert isinstance(result, ScoreResult)


def test_good_mix_scores_higher_than_clipped_mix():
    good = score(GOOD_MIX)
    bad = score(CLIPPED_MIX)
    assert good.overall > bad.overall


def test_overall_is_bounded_0_to_100():
    result = score(GOOD_MIX)
    assert 0.0 <= result.overall <= 100.0


def test_breakdown_has_expected_keys():
    result = score(GOOD_MIX)
    assert set(result.breakdown.keys()) == {
        "loudness", "clipping", "spectral_balance", "dynamic_range", "stereo_width",
    }


def test_clipping_penalizes_score_heavily():
    clean = score(GOOD_MIX)
    clipped = score({**GOOD_MIX, "clipping_ratio": 0.1})
    assert clipped.breakdown["clipping"] < clean.breakdown["clipping"] - 30
