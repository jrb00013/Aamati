from unittest.mock import patch, MagicMock

from aamati_ml.compare_songs import compare, _result_to_json_dict
from aamati_ml.src.core.llm_critic import CriticVerdict
from aamati_ml.src.core.rlaif_labeler import MoodLabel

FAKE_FEATURES = {
    "integrated_lufs": -14.0, "true_peak_dbfs": -1.0, "clipping_ratio": 0.0,
    "low_energy_ratio": 0.33, "mid_energy_ratio": 0.33, "high_energy_ratio": 0.34,
    "crest_factor_db": 12.0, "stereo_correlation": 0.3,
}


FAKE_EMOTIONAL = {"tempo_bpm": 120.0, "key": "C", "mode": "major", "mode_confidence": 0.8}
FAKE_CHARACTER = {"label": "uplifting/energetic", "descriptor": "..."}
FAKE_MOOD = MoodLabel(primary="uplifting", secondary="energetic", confidence=0.8, source="heuristic")

_COMPARE_PATCHES = [
    "aamati_ml.compare_songs.extract_audio_features",
    "aamati_ml.compare_songs.extract_emotional_features",
    "aamati_ml.compare_songs.classify_emotional_character",
    "aamati_ml.compare_songs.auto_label_mood",
    "aamati_ml.compare_songs.LabelLog",
    "aamati_ml.compare_songs.route_critique",
    "aamati_ml.compare_songs.JudgmentLog",
]


def _apply_common_mocks(
    mock_extract,
    mock_extract_emotional,
    mock_classify,
    mock_auto_label,
    mock_label_log_cls,
    mock_route_critique,
    mock_log_cls,
):
    mock_extract.return_value = dict(FAKE_FEATURES)
    mock_extract_emotional.return_value = dict(FAKE_EMOTIONAL)
    mock_classify.return_value = dict(FAKE_CHARACTER)
    mock_auto_label.return_value = FAKE_MOOD
    mock_label_log_cls.return_value = MagicMock()
    mock_route_critique.return_value = CriticVerdict(
        preferred_index=1, critique="B is better", available=True
    )
    mock_log_cls.return_value = MagicMock()


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_uses_llm_verdict_when_available(
    mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    _apply_common_mocks(
        mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    result = compare(["a.wav", "b.wav"])
    assert result["winner_index"] == 1
    assert result["verdict"].available is True


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_falls_back_to_score_when_llm_unavailable(
    mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    _apply_common_mocks(
        mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    mock_extract.side_effect = [
        dict(FAKE_FEATURES),
        {**FAKE_FEATURES, "clipping_ratio": 0.2, "true_peak_dbfs": 1.0},
    ]
    mock_route_critique.return_value = CriticVerdict(
        preferred_index=None, critique="", available=False
    )
    result = compare(["clean.wav", "clipped.wav"])
    assert result["winner_index"] == 0


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_logs_the_judgment(
    mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    _apply_common_mocks(
        mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    mock_log_instance = MagicMock()
    mock_log_cls.return_value = mock_log_instance
    compare(["a.wav", "b.wav"])
    mock_log_instance.append.assert_called_once()


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_passes_providers_through_to_router(
    mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    _apply_common_mocks(
        mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    compare(["a.wav", "b.wav"], providers=["ollama", "claude"])
    call_args = mock_route_critique.call_args
    assert call_args.kwargs.get("providers") == ["ollama", "claude"] or call_args.args[1] == [
        "ollama",
        "claude",
    ]


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_merges_emotional_features_into_song_features(
    mock_extract_audio, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    _apply_common_mocks(
        mock_extract_audio, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    mock_extract_emotional.return_value = {
        "tempo_bpm": 128.0, "key": "A", "mode": "minor", "mode_confidence": 0.7,
    }
    mock_classify.return_value = {"label": "intense/frantic", "descriptor": "fast and dark"}
    result = compare(["a.wav", "b.wav"])
    song_features = result["songs"][0]["features"]
    assert song_features["tempo_bpm"] == 128.0
    assert song_features["mode"] == "minor"
    assert song_features["emotional_character"] == "intense/frantic"
    assert song_features["primary_mood"] == "uplifting"


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_result_to_json_dict_is_json_serializable_and_matches_shape(
    mock_extract_audio, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    import json

    _apply_common_mocks(
        mock_extract_audio, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    result = compare(["a.wav", "b.wav"])
    payload = _result_to_json_dict(result)
    serialized = json.dumps(payload)
    reparsed = json.loads(serialized)

    assert reparsed["winner_index"] == 1
    assert reparsed["critique"] == "B is better"
    assert reparsed["critic_available"] is True
    assert len(reparsed["songs"]) == 2
    for song in reparsed["songs"]:
        assert set(song.keys()) == {
            "path", "score_overall", "score_breakdown", "emotional_character",
            "primary_mood", "secondary_mood", "mood_label_source",
            "tempo_bpm", "key", "mode",
        }


@patch("aamati_ml.compare_songs.JudgmentLog")
@patch("aamati_ml.compare_songs.route_critique")
@patch("aamati_ml.compare_songs.LabelLog")
@patch("aamati_ml.compare_songs.auto_label_mood")
@patch("aamati_ml.compare_songs.classify_emotional_character")
@patch("aamati_ml.compare_songs.extract_emotional_features")
@patch("aamati_ml.compare_songs.extract_audio_features")
def test_compare_logs_rlaif_mood_labels(
    mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
    mock_label_log_cls, mock_route_critique, mock_log_cls,
):
    _apply_common_mocks(
        mock_extract, mock_extract_emotional, mock_classify, mock_auto_label,
        mock_label_log_cls, mock_route_critique, mock_log_cls,
    )
    label_log = MagicMock()
    mock_label_log_cls.return_value = label_log
    compare(["a.wav", "b.wav"])
    assert label_log.append.call_count == 2
    assert mock_auto_label.call_count == 2
