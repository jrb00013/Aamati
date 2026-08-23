"""Self-learning mood classifier trained on RLAIF label logs.

Trains a scikit-learn classifier on (features → primary_mood) pairs logged
by the RLAIF auto-labeler. Once saved, auto_label_mood prefers this student
model when confidence is high enough — closing the self-learning loop.
"""

from __future__ import annotations

import argparse
import os
import sys

from joblib import dump, load
from sklearn.ensemble import RandomForestClassifier

from ..core.label_log import LabelLog
from ..utils.mood_mappings import MOOD_FEATURE_MAP

_FEATURE_KEYS = [
    "tempo",
    "tempo_bpm",
    "swing",
    "density",
    "dynamic_range",
    "energy",
    "integrated_lufs",
    "true_peak_dbfs",
    "clipping_ratio",
    "crest_factor_db",
    "stereo_correlation",
    "low_energy_ratio",
    "mid_energy_ratio",
    "high_energy_ratio",
    "mode_confidence",
]

_MODE_MAJOR = 1.0
_MODE_MINOR = -1.0
_MODE_UNKNOWN = 0.0

MOODS = list(MOOD_FEATURE_MAP.keys())


def _vectorize(features: dict) -> list:
    values = []
    for key in _FEATURE_KEYS:
        raw = features.get(key, 0.0)
        try:
            values.append(float(raw))
        except (TypeError, ValueError):
            values.append(0.0)
    mode = str(features.get("mode", "")).lower()
    if mode == "major":
        values.append(_MODE_MAJOR)
    elif mode == "minor":
        values.append(_MODE_MINOR)
    else:
        values.append(_MODE_UNKNOWN)
    return values


class MoodLabelModel:
    def __init__(self):
        self._classifier = None
        self._classes = list(MOODS)

    def train(self, log_path: str, min_entries: int = 20) -> None:
        entries = LabelLog(log_path).read_all()
        if len(entries) < min_entries:
            raise ValueError(
                f"Need at least {min_entries} RLAIF mood labels to train, "
                f"found {len(entries)}. Keep running compare_songs / the "
                "training pipeline to accumulate auto-labels."
            )

        X, y = [], []
        for entry in entries:
            primary = entry.get("primary_mood")
            features = entry.get("features") or {}
            if primary not in MOODS or not features:
                continue
            X.append(_vectorize(features))
            y.append(primary)

        if len(X) < min_entries:
            raise ValueError(
                f"Only {len(X)} usable labeled rows after filtering; need {min_entries}."
            )

        classifier = RandomForestClassifier(
            n_estimators=120, random_state=42, class_weight="balanced"
        )
        classifier.fit(X, y)
        self._classifier = classifier
        self._classes = list(classifier.classes_)

    def predict(self, features: dict) -> tuple:
        if self._classifier is None:
            raise RuntimeError("MoodLabelModel must be trained or loaded before predicting.")
        vector = [_vectorize(features)]
        proba = self._classifier.predict_proba(vector)[0]
        idx = int(proba.argmax())
        return str(self._classifier.classes_[idx]), float(proba[idx])

    def save(self, path: str) -> None:
        directory = os.path.dirname(path)
        if directory:
            os.makedirs(directory, exist_ok=True)
        dump({"classifier": self._classifier, "classes": self._classes}, path)

    @classmethod
    def load(cls, path: str) -> "MoodLabelModel":
        payload = load(path)
        instance = cls()
        if isinstance(payload, dict) and "classifier" in payload:
            instance._classifier = payload["classifier"]
            instance._classes = list(payload.get("classes") or MOODS)
        else:
            # Backward-compatible: raw estimator dump
            instance._classifier = payload
        return instance


def main(argv: list = None) -> int:
    parser = argparse.ArgumentParser(
        description="Train the self-learning mood label model from RLAIF logs."
    )
    parser.add_argument(
        "--log-path",
        default=os.path.join(
            os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
            "data",
            "mood_labels.jsonl",
        ),
        help="Path to mood_labels.jsonl",
    )
    parser.add_argument(
        "--output",
        default=os.path.join(
            os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
            "models",
            "trained",
            "mood_label_model.joblib",
        ),
        help="Where to save the trained student model",
    )
    parser.add_argument("--min-entries", type=int, default=20)
    args = parser.parse_args(argv)

    model = MoodLabelModel()
    model.train(args.log_path, min_entries=args.min_entries)
    model.save(args.output)
    print(f"Saved mood label model to {args.output} ({LabelLog(args.log_path).count()} labels)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
