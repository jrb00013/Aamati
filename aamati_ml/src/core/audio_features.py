"""Audio-file feature extraction for the mix-quality scorer.

All features are derived signal-processing quantities, never raw audio —
this is what gets sent onward to the LLM critic (see llm_critic.py), so
nothing here should leak raw sample data.
"""

import numpy as np
import soundfile as sf


def _to_mono(data: np.ndarray) -> np.ndarray:
    if data.ndim == 1:
        return data
    return data.mean(axis=1)


def _integrated_lufs_approx(mono: np.ndarray) -> float:
    # Simplified mean-square loudness approximation (not full ITU-R BS.1770
    # k-weighting) — good enough for relative mix-quality comparison.
    mean_square = np.mean(np.square(mono))
    if mean_square <= 1e-12:
        return -100.0
    return 10.0 * np.log10(mean_square)


def _true_peak_dbfs(data: np.ndarray) -> float:
    peak = np.max(np.abs(data)) if data.size else 0.0
    if peak <= 1e-12:
        return -100.0
    return 20.0 * np.log10(peak)


def _clipping_ratio(data: np.ndarray, threshold: float = 0.999) -> float:
    if data.size == 0:
        return 0.0
    return float(np.mean(np.abs(data) >= threshold))


def _band_energy_ratios(mono: np.ndarray, sr: int) -> tuple:
    spectrum = np.abs(np.fft.rfft(mono))
    freqs = np.fft.rfftfreq(len(mono), d=1.0 / sr)
    low_mask = freqs < 250
    mid_mask = (freqs >= 250) & (freqs < 4000)
    high_mask = freqs >= 4000

    total_energy = np.sum(spectrum ** 2) + 1e-12
    low = float(np.sum(spectrum[low_mask] ** 2) / total_energy)
    mid = float(np.sum(spectrum[mid_mask] ** 2) / total_energy)
    high = float(np.sum(spectrum[high_mask] ** 2) / total_energy)
    return low, mid, high


def _crest_factor_db(mono: np.ndarray) -> float:
    peak = np.max(np.abs(mono)) if mono.size else 0.0
    rms = np.sqrt(np.mean(np.square(mono))) if mono.size else 0.0
    if rms <= 1e-12 or peak <= 1e-12:
        return 0.0
    return 20.0 * np.log10(peak / rms)


def _stereo_correlation(data: np.ndarray) -> float:
    if data.ndim == 1 or data.shape[1] < 2:
        return 1.0
    left, right = data[:, 0], data[:, 1]
    if np.std(left) < 1e-12 or np.std(right) < 1e-12:
        return 1.0
    return float(np.corrcoef(left, right)[0, 1])


def extract_audio_features(path: str) -> dict:
    data, sr = sf.read(path, always_2d=False)
    mono = _to_mono(data)

    low, mid, high = _band_energy_ratios(mono, sr)

    return {
        "integrated_lufs": _integrated_lufs_approx(mono),
        "true_peak_dbfs": _true_peak_dbfs(data),
        "clipping_ratio": _clipping_ratio(data),
        "low_energy_ratio": low,
        "mid_energy_ratio": mid,
        "high_energy_ratio": high,
        "crest_factor_db": _crest_factor_db(mono),
        "stereo_correlation": _stereo_correlation(data),
    }
