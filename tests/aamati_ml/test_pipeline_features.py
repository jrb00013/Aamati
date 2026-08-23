from unittest.mock import MagicMock

import pytest

from aamati_ml.src.core.pipeline_features import extract_pipeline_midi_features, is_midi_path


def test_is_midi_path():
    assert is_midi_path("groove.mid")
    assert is_midi_path("GROOVE.MIDI")
    assert not is_midi_path("song.wav")


def test_extract_pipeline_midi_features_normalizes_tempo():
    fake_extractor = MagicMock()
    fake_extractor.extract_features.return_value = {
        "tempo": 128.0,
        "density": 12.0,
        "energy": 4.0,
        "dynamic_range": 30.0,
        "swing": 0.1,
    }
    fake_cls = MagicMock(return_value=fake_extractor)
    features = extract_pipeline_midi_features("demo.mid", extractor_cls=fake_cls)
    assert features["tempo_bpm"] == 128.0
    assert features["source_pipeline"] == "groove_midi"
    assert features["density"] == 12.0


def test_extract_pipeline_midi_features_raises_on_failure():
    fake_extractor = MagicMock()
    fake_extractor.extract_features.return_value = None
    fake_cls = MagicMock(return_value=fake_extractor)
    with pytest.raises(ValueError):
        extract_pipeline_midi_features("broken.mid", extractor_cls=fake_cls)
