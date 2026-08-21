import numpy as np
import soundfile as sf
import pytest

from aamati_ml.src.core.audio_features import extract_audio_features

SR = 44100


def _write_wav(tmp_path, name, data, sr=SR):
    path = tmp_path / name
    sf.write(str(path), data, sr)
    return str(path)


def test_extract_returns_all_expected_keys(tmp_path):
    t = np.linspace(0, 1.0, SR, endpoint=False)
    tone = 0.3 * np.sin(2 * np.pi * 440 * t)
    stereo = np.stack([tone, tone], axis=1)
    path = _write_wav(tmp_path, "tone.wav", stereo)

    features = extract_audio_features(path)

    expected_keys = {
        "integrated_lufs", "true_peak_dbfs", "clipping_ratio",
        "low_energy_ratio", "mid_energy_ratio", "high_energy_ratio",
        "crest_factor_db", "stereo_correlation",
    }
    assert expected_keys.issubset(features.keys())


def test_clipped_audio_has_higher_clipping_ratio_than_clean(tmp_path):
    t = np.linspace(0, 1.0, SR, endpoint=False)
    clean = 0.3 * np.sin(2 * np.pi * 440 * t)
    clipped = np.clip(2.0 * np.sin(2 * np.pi * 440 * t), -1.0, 1.0)

    clean_path = _write_wav(tmp_path, "clean.wav", np.stack([clean, clean], axis=1))
    clipped_path = _write_wav(tmp_path, "clipped.wav", np.stack([clipped, clipped], axis=1))

    clean_features = extract_audio_features(clean_path)
    clipped_features = extract_audio_features(clipped_path)

    assert clipped_features["clipping_ratio"] > clean_features["clipping_ratio"]


def test_silence_has_very_low_lufs(tmp_path):
    silence = np.zeros((SR, 2))
    path = _write_wav(tmp_path, "silence.wav", silence)
    features = extract_audio_features(path)
    assert features["integrated_lufs"] < -60.0


def test_mono_file_has_full_stereo_correlation(tmp_path):
    t = np.linspace(0, 1.0, SR, endpoint=False)
    tone = 0.3 * np.sin(2 * np.pi * 440 * t)
    path = _write_wav(tmp_path, "mono.wav", tone)
    features = extract_audio_features(path)
    assert features["stereo_correlation"] == pytest.approx(1.0, abs=1e-6)
