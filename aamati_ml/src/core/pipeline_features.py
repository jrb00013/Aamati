"""Bridge the original groove/mood FeatureExtractor into analysis.

Gives compare_songs and the RLAIF labeler the same MIDI feature schema the
training pipeline already produces, so analysis feels like the music AI bot
processing a track rather than a bare mix-quality meter.
"""

import os
from typing import Optional

_MIDI_EXTENSIONS = {".mid", ".midi"}

_DEFAULT_MODELS_DIR = os.path.join(
    os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
    "ModelClassificationScripts",
    "models",
)


def is_midi_path(path: str) -> bool:
    return os.path.splitext(path)[1].lower() in _MIDI_EXTENSIONS


def extract_pipeline_midi_features(
    path: str,
    models_dir: Optional[str] = None,
    extractor_cls=None,
) -> dict:
    """Run the original FeatureExtractor on a MIDI file.

    Raises ValueError if extraction fails or pretty_midi/models are unavailable,
    so callers can skip the file without crashing the whole comparison.

    `extractor_cls` is injectable for tests (avoids requiring pretty_midi in CI).
    """
    if extractor_cls is None:
        try:
            from .feature_extractor import FeatureExtractor as extractor_cls
        except Exception as exc:
            raise ValueError(f"Original groove pipeline unavailable: {exc}") from exc

    extractor = extractor_cls(models_dir or _DEFAULT_MODELS_DIR)
    features = extractor.extract_features(path)
    if not features:
        raise ValueError(f"Groove feature extraction failed for {path}")

    out = dict(features)
    if "tempo" in out and "tempo_bpm" not in out:
        try:
            out["tempo_bpm"] = float(out["tempo"])
        except (TypeError, ValueError):
            out["tempo_bpm"] = 0.0
    out["source_pipeline"] = "groove_midi"
    return out
