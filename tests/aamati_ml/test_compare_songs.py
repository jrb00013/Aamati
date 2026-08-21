from unittest.mock import patch, MagicMock

from aamati_ml.compare_songs import compare
from aamati_ml.src.core.llm_critic import CriticVerdict
from aamati_ml.src.core.mix_quality_scorer import ScoreResult

FAKE_FEATURES = {
    "integrated_lufs": -14.0, "true_peak_dbfs": -1.0, "clipping_ratio": 0.0,
    "low_energy_ratio": 0.33, "mid_energy_ratio": 0.33, "high_energy_ratio": 0.34,
    "crest_factor_db": 12.0, "stereo_correlation": 0.3,
}


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_uses_llm_verdict_when_available(mock_extract, mock_critique, mock_log_cls):
    mock_extract.return_value = FAKE_FEATURES
    mock_critique.return_value = CriticVerdict(preferred_index=1, critique="B is better", available=True)
    mock_log_cls.return_value = MagicMock()

    result = compare(["a.wav", "b.wav"])

    assert result["winner_index"] == 1
    assert result["verdict"].available is True


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_falls_back_to_score_when_llm_unavailable(mock_extract, mock_critique, mock_log_cls):
    mock_extract.side_effect = [
        FAKE_FEATURES,
        {**FAKE_FEATURES, "clipping_ratio": 0.2, "true_peak_dbfs": 1.0},
    ]
    mock_critique.return_value = CriticVerdict(preferred_index=None, critique="", available=False)
    mock_log_cls.return_value = MagicMock()

    result = compare(["clean.wav", "clipped.wav"])

    assert result["winner_index"] == 0


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.critique")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_logs_the_judgment(mock_extract, mock_critique, mock_log_cls):
    mock_extract.return_value = FAKE_FEATURES
    mock_critique.return_value = CriticVerdict(preferred_index=0, critique="fine", available=True)
    mock_log_instance = MagicMock()
    mock_log_cls.return_value = mock_log_instance

    compare(["a.wav", "b.wav"])

    mock_log_instance.append.assert_called_once()
