import numpy as np
import soundfile as sf

from aamati_ml.src.core.emotional_features import (
    _estimate_key_and_mode,
    extract_emotional_features,
)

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


def test_estimate_key_and_mode_constant_chroma_returns_unknown():
    # Note: this calls the helper directly with a degenerate zero-variance
    # vector, which still triggers numpy's internal corrcoef RuntimeWarning
    # (the upstream guard in extract_emotional_features avoids that by
    # short-circuiting before this helper is ever called; see the
    # end-to-end test below for the warning-free path).
    key, mode, confidence = _estimate_key_and_mode(np.ones(12))
    assert (key, mode, confidence) == ("unknown", "unknown", 0.0)


def test_degrades_gracefully_on_constant_dc_audio(tmp_path, monkeypatch, recwarn):
    # A degenerate zero-variance chroma vector (e.g. from a constant/silent
    # signal that still produces a nonzero, flat chroma reading) must not
    # fabricate a key/mode via the upstream short-circuit guard.
    import librosa

    class _FakeChroma:
        def mean(self, axis):
            return np.ones(12)

    monkeypatch.setattr(librosa.feature, "chroma_cqt", lambda y, sr: _FakeChroma())

    constant_signal = np.full(SR * 2, 0.5, dtype=np.float32)
    path = tmp_path / "constant_dc.wav"
    sf.write(str(path), constant_signal, SR)
    features = extract_emotional_features(str(path))
    assert features["mode"] == "unknown"
    assert features["key"] == "unknown"
    assert features["mode_confidence"] == 0.0
    runtime_warnings = [w for w in recwarn.list if issubclass(w.category, RuntimeWarning)]
    assert not runtime_warnings, f"unexpected RuntimeWarnings: {runtime_warnings}"


def test_degrades_gracefully_on_missing_file():
    features = extract_emotional_features("/nonexistent/path/does_not_exist.wav")
    assert features == {
        "tempo_bpm": 0.0,
        "key": "unknown",
        "mode": "unknown",
        "mode_confidence": 0.0,
    }
