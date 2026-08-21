import numpy as np
import soundfile as sf

from aamati_ml.src.core.emotional_features import extract_emotional_features

SR = 22050


def _write_click_track(tmp_path, name, bpm=120.0, duration_s=8.0, sr=SR):
    interval = 60.0 / bpm
    n_samples = int(duration_s * sr)
    audio = np.zeros(n_samples)
    t = 0.0
    while t < duration_s:
        idx = int(t * sr)
        click_len = int(0.01 * sr)
        end = min(idx + click_len, n_samples)
        audio[idx:end] = 0.9
        t += interval
    path = tmp_path / name
    sf.write(str(path), audio, sr)
    return str(path)


def test_extract_returns_all_expected_keys(tmp_path):
    path = _write_click_track(tmp_path, "clicks.wav", bpm=120.0)
    features = extract_emotional_features(path)
    assert set(features.keys()) == {"tempo_bpm", "key", "mode", "mode_confidence"}


def test_tempo_is_in_reasonable_range_for_120bpm_click_track(tmp_path):
    path = _write_click_track(tmp_path, "clicks.wav", bpm=120.0)
    features = extract_emotional_features(path)
    # Tempo estimation on a pure click track can octave-error (60/120/240);
    # assert it lands on a musically-related multiple, not an exact match.
    assert features["tempo_bpm"] > 0.0
    ratio = features["tempo_bpm"] / 120.0
    assert any(abs(ratio - r) < 0.15 for r in (0.5, 1.0, 2.0))


def test_mode_is_major_or_minor_or_unknown(tmp_path):
    path = _write_click_track(tmp_path, "clicks.wav", bpm=100.0)
    features = extract_emotional_features(path)
    assert features["mode"] in ("major", "minor", "unknown")


def test_degrades_gracefully_on_silent_audio(tmp_path):
    silence = np.zeros(SR * 2)
    path = tmp_path / "silence.wav"
    sf.write(str(path), silence, SR)
    features = extract_emotional_features(str(path))
    assert features["tempo_bpm"] >= 0.0
    assert features["mode"] in ("major", "minor", "unknown")


def test_degrades_gracefully_on_missing_file():
    features = extract_emotional_features("/nonexistent/path/does_not_exist.wav")
    assert features == {
        "tempo_bpm": 0.0,
        "key": "unknown",
        "mode": "unknown",
        "mode_confidence": 0.0,
    }
