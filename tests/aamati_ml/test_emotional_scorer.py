from aamati_ml.src.core.emotional_scorer import classify_emotional_character


def test_fast_major_is_uplifting():
    result = classify_emotional_character(tempo_bpm=160.0, mode="major")
    assert result["label"] == "uplifting/energetic"


def test_slow_minor_is_somber():
    result = classify_emotional_character(tempo_bpm=70.0, mode="minor")
    assert result["label"] == "somber/melancholic"


def test_medium_major_is_warm():
    result = classify_emotional_character(tempo_bpm=110.0, mode="major")
    assert result["label"] == "warm/content"


def test_medium_minor_is_tense():
    result = classify_emotional_character(tempo_bpm=110.0, mode="minor")
    assert result["label"] == "tense/brooding"


def test_fast_minor_is_intense():
    result = classify_emotional_character(tempo_bpm=170.0, mode="minor")
    assert result["label"] == "intense/frantic"


def test_slow_major_is_reflective():
    result = classify_emotional_character(tempo_bpm=65.0, mode="major")
    assert result["label"] == "reflective/gentle"


def test_unknown_mode_returns_neutral_fallback():
    result = classify_emotional_character(tempo_bpm=120.0, mode="unknown")
    assert result["label"] == "indeterminate"
    assert "could not be determined" in result["descriptor"]


def test_zero_tempo_returns_indeterminate():
    result = classify_emotional_character(tempo_bpm=0.0, mode="minor")
    assert result["label"] == "indeterminate"


def test_result_always_has_label_and_descriptor_keys():
    for tempo in (50.0, 110.0, 200.0):
        for mode in ("major", "minor", "unknown"):
            result = classify_emotional_character(tempo_bpm=tempo, mode=mode)
            assert set(result.keys()) == {"label", "descriptor"}
