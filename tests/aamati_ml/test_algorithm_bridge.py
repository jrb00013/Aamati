import json

from aamati_ml.mcp.algorithm_bridge import json_dumps, score_lyrics, score_mix


def test_score_lyrics_ok():
    payload = score_lyrics("Midnight ledger, I balance the pain in the margins")
    assert payload["status"] == "ok"
    assert "overall" in payload["result"]


def test_score_mix_from_features():
    features = {
        "integrated_lufs": -14.0,
        "clipping_ratio": 0.0,
        "true_peak_dbfs": -2.0,
        "low_energy_ratio": 1 / 3,
        "mid_energy_ratio": 1 / 3,
        "high_energy_ratio": 1 / 3,
        "stereo_correlation": 0.3,
        "crest_factor_db": 12.0,
    }
    payload = score_mix(features=features)
    assert payload["status"] == "ok"
    assert payload["result"]["overall"] > 50


def test_json_dumps_compact():
    s = json_dumps({"status": "ok", "a": 1})
    assert json.loads(s) == {"status": "ok", "a": 1}