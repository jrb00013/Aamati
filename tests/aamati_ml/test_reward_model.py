import json
import pytest

from aamati_ml.src.models.reward_model import RewardModel

FEATURE_KEYS = [
    "integrated_lufs", "true_peak_dbfs", "clipping_ratio",
    "low_energy_ratio", "mid_energy_ratio", "high_energy_ratio",
    "crest_factor_db", "stereo_correlation",
]


def _write_log(path, n):
    with open(path, "w", encoding="utf-8") as f:
        for i in range(n):
            good = {k: 0.0 for k in FEATURE_KEYS}
            good["integrated_lufs"] = -14.0
            good["clipping_ratio"] = 0.0
            bad = {k: 0.0 for k in FEATURE_KEYS}
            bad["integrated_lufs"] = -14.0
            bad["clipping_ratio"] = 0.2
            entry = {
                "songs": [{"path": "good.wav", "features": good}, {"path": "bad.wav", "features": bad}],
                "preferred_index": 0,
                "critique": "good.wav is cleaner",
                "timestamp": str(i),
            }
            f.write(json.dumps(entry) + "\n")


def test_train_raises_below_minimum_entries(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    _write_log(log_path, 5)
    model = RewardModel()
    with pytest.raises(ValueError):
        model.train(str(log_path), min_entries=20)


def test_train_succeeds_with_enough_entries(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    _write_log(log_path, 25)
    model = RewardModel()
    model.train(str(log_path), min_entries=20)
    good = {k: 0.0 for k in FEATURE_KEYS}
    good["integrated_lufs"] = -14.0
    good["clipping_ratio"] = 0.0
    bad = {**good, "clipping_ratio": 0.2}
    assert model.predict(good) > model.predict(bad)


def test_reward_model_prefers_clean_mix_even_when_both_logged_as_preferred(tmp_path):
    """A clean mix should score higher than a clipped mix even if the
    judgment log happened to mark the clipped one as 'preferred' -- the
    deterministic score is blended into the target, not just the binary
    preference label."""
    log_path = tmp_path / "judgments.jsonl"
    clean = {k: 0.0 for k in FEATURE_KEYS}
    clean["integrated_lufs"] = -14.0
    clean["clipping_ratio"] = 0.0
    clean["crest_factor_db"] = 12.0
    clipped = {k: 0.0 for k in FEATURE_KEYS}
    clipped["integrated_lufs"] = -14.0
    clipped["clipping_ratio"] = 0.3
    clipped["crest_factor_db"] = 2.0

    with open(log_path, "w", encoding="utf-8") as f:
        for i in range(25):
            entry = {
                "songs": [{"path": "clipped.wav", "features": clipped}, {"path": "clean.wav", "features": clean}],
                "preferred_index": 0,
                "critique": "preferred the clipped one this time",
                "timestamp": str(i),
            }
            f.write(json.dumps(entry) + "\n")

    model = RewardModel()
    model.train(str(log_path), min_entries=20)

    assert model.predict(clean) > model.predict(clipped)


def test_save_and_load_round_trip(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    _write_log(log_path, 25)
    model = RewardModel()
    model.train(str(log_path), min_entries=20)
    save_path = tmp_path / "reward_model.joblib"
    model.save(str(save_path))

    loaded = RewardModel.load(str(save_path))
    good = {k: 0.0 for k in FEATURE_KEYS}
    good["integrated_lufs"] = -14.0
    assert loaded.predict(good) == pytest.approx(model.predict(good))
