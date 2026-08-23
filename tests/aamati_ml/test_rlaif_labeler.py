from unittest.mock import MagicMock, patch

from aamati_ml.src.core.rlaif_labeler import (
    MoodLabel,
    auto_label_mood,
    heuristic_mood_from_features,
    _parse_label_response,
)


def test_heuristic_chill_from_slow_sparse():
    label = heuristic_mood_from_features({"tempo": 70, "density": 5, "energy": 1, "dynamic_range": 40})
    assert label.primary == "chill"
    assert label.source == "heuristic"


def test_heuristic_energetic_from_fast_dense():
    label = heuristic_mood_from_features({"tempo_bpm": 160, "density": 25, "energy": 5, "dynamic_range": 40})
    assert label.primary == "energetic"


def test_parse_label_response_accepts_valid_json():
    label = _parse_label_response(
        '{"primary_mood": "dreamy", "secondary_mood": "chill", "confidence": 0.9}'
    )
    assert label == MoodLabel("dreamy", "chill", 0.9, "rlaif")


def test_parse_label_response_rejects_unknown_mood():
    assert _parse_label_response('{"primary_mood": "jazzy", "secondary_mood": "chill"}') is None


def test_auto_label_falls_back_to_heuristic_when_providers_fail():
    with patch.dict("os.environ", {"AAMATI_CRITIC_PROVIDERS": "claude"}, clear=False):
        with patch("aamati_ml.src.core.rlaif_labeler._llm_label_claude", return_value=None):
            label = auto_label_mood(
                {"tempo": 70, "density": 5, "energy": 1, "dynamic_range": 40},
                providers=["claude"],
                model_path="/nonexistent/model.joblib",
            )
    assert label.source == "heuristic"
    assert label.primary == "chill"


def test_auto_label_prefers_rlaif_teacher_over_heuristic():
    teacher = MoodLabel("romantic", "dreamy", 0.88, "rlaif")

    def _fake_teacher(_features):
        return teacher

    with patch.dict(
        "aamati_ml.src.core.rlaif_labeler._PROVIDER_FNS",
        {"ollama": _fake_teacher},
    ):
        label = auto_label_mood(
            {"tempo": 90, "density": 10},
            providers=["ollama"],
            model_path=None,
        )
    assert label.source == "rlaif"
    assert label.primary == "romantic"


def test_auto_label_prefers_confident_learned_student():
    fake_model = MagicMock()
    fake_model.predict.return_value = ("focused", 0.91)

    with patch("aamati_ml.src.models.mood_label_model.MoodLabelModel.load", return_value=fake_model):
        with patch("os.path.exists", return_value=True):
            label = auto_label_mood(
                {"tempo": 120, "density": 12},
                providers=[],
                model_path="/tmp/mood_label_model.joblib",
                min_learned_confidence=0.55,
            )
    assert label.source == "learned"
    assert label.primary == "focused"
    assert label.confidence == 0.91
