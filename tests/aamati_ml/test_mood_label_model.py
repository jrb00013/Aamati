import json
import pytest

from aamati_ml.src.models.mood_label_model import MoodLabelModel, _vectorize


def _write_labels(path, n, moods=("chill", "energetic", "focused", "dreamy")):
    with open(path, "w", encoding="utf-8") as f:
        for i in range(n):
            mood = moods[i % len(moods)]
            features = {
                "tempo": 80 + (i % 5) * 20,
                "tempo_bpm": 80 + (i % 5) * 20,
                "density": 5 + (i % 4) * 5,
                "energy": float(i % 7),
                "dynamic_range": 20 + i,
                "integrated_lufs": -14.0,
                "crest_factor_db": 12.0,
                "clipping_ratio": 0.0,
                "mode": "major" if i % 2 == 0 else "minor",
                "mode_confidence": 0.7,
            }
            entry = {
                "path": f"song_{i}.wav",
                "features": features,
                "primary_mood": mood,
                "secondary_mood": mood,
                "confidence": 0.8,
                "source": "rlaif",
                "timestamp": str(i),
            }
            f.write(json.dumps(entry) + "\n")


def test_vectorize_is_fixed_length():
    vec = _vectorize({"tempo": 120, "mode": "major"})
    assert len(vec) == 16  # 15 numeric keys + mode


def test_train_raises_below_minimum(tmp_path):
    log_path = tmp_path / "mood_labels.jsonl"
    _write_labels(log_path, 5)
    with pytest.raises(ValueError):
        MoodLabelModel().train(str(log_path), min_entries=20)


def test_train_predict_roundtrip(tmp_path):
    log_path = tmp_path / "mood_labels.jsonl"
    model_path = tmp_path / "mood_label_model.joblib"
    _write_labels(log_path, 40)

    model = MoodLabelModel()
    model.train(str(log_path), min_entries=20)
    model.save(str(model_path))

    loaded = MoodLabelModel.load(str(model_path))
    mood, confidence = loaded.predict({
        "tempo": 80, "tempo_bpm": 80, "density": 5, "energy": 1.0,
        "dynamic_range": 25, "integrated_lufs": -14.0, "crest_factor_db": 12.0,
        "clipping_ratio": 0.0, "mode": "major", "mode_confidence": 0.7,
    })
    assert isinstance(mood, str)
    assert 0.0 <= confidence <= 1.0
