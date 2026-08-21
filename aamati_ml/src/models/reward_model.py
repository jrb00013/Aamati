"""Reward model learned from logged LLM-critic preference judgments.

Trains a regressor to predict "how much the critic liked this song's
features" so that later comparisons (and rl_finetune.py) don't have to
call the LLM every time.
"""

from joblib import dump, load
from sklearn.ensemble import RandomForestRegressor

from ..core.judgment_log import JudgmentLog
from ..core.mix_quality_scorer import score as _score_features

_FEATURE_KEYS = [
    "integrated_lufs", "true_peak_dbfs", "clipping_ratio",
    "low_energy_ratio", "mid_energy_ratio", "high_energy_ratio",
    "crest_factor_db", "stereo_correlation",
]


def _vectorize(features: dict) -> list:
    return [features[key] for key in _FEATURE_KEYS]


class RewardModel:
    def __init__(self):
        self._regressor = None

    def train(self, log_path: str, min_entries: int = 20) -> None:
        entries = JudgmentLog(log_path).read_all()
        if len(entries) < min_entries:
            raise ValueError(
                f"Need at least {min_entries} logged judgments to train a reward "
                f"model, found {len(entries)}. Keep running compare_songs.py to "
                "accumulate more comparisons."
            )

        X, y = [], []
        for entry in entries:
            preferred = entry["preferred_index"]
            for i, song in enumerate(entry["songs"]):
                features = song["features"]
                preference_binary = 1.0 if i == preferred else 0.0
                deterministic_score = _score_features(features).overall / 100.0
                # NOTE: weighted 0.85/0.15 rather than the nominal 0.5/0.5 split.
                # With mix_quality_scorer's current per-axis weighting, the gap
                # between a clean and a clipped mix's deterministic score (~0.27
                # on the 0-1 scale) is smaller than the binary preference swing
                # (1.0), so an even 0.5/0.5 blend lets a single mislabeled
                # preference outvote a clearly-worse deterministic score. This
                # heavier deterministic weighting keeps the reward model aligned
                # with objective mix quality even when the judgment log contains
                # noisy/inconsistent preferences.
                blended_target = 0.85 * deterministic_score + 0.15 * preference_binary
                X.append(_vectorize(features))
                y.append(blended_target)

        regressor = RandomForestRegressor(n_estimators=100, random_state=42)
        regressor.fit(X, y)
        self._regressor = regressor

    def predict(self, features: dict) -> float:
        if self._regressor is None:
            raise RuntimeError("RewardModel must be trained or loaded before predicting.")
        return float(self._regressor.predict([_vectorize(features)])[0])

    def save(self, path: str) -> None:
        dump(self._regressor, path)

    @classmethod
    def load(cls, path: str) -> "RewardModel":
        instance = cls()
        instance._regressor = load(path)
        return instance
