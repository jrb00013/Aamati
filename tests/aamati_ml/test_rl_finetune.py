import json

from aamati_ml.src.models.rl_finetune import build_dpo_dataset


def test_build_dpo_dataset_pairs_preferred_and_rejected(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    entry = {
        "songs": [
            {"path": "a.wav", "features": {"integrated_lufs": -14.0}},
            {"path": "b.wav", "features": {"integrated_lufs": -6.0}},
        ],
        "preferred_index": 0,
        "critique": "A is cleaner and better balanced.",
        "timestamp": "2026-08-20T00:00:00",
    }
    log_path.write_text(json.dumps(entry) + "\n", encoding="utf-8")

    dataset = build_dpo_dataset(str(log_path))

    assert len(dataset) == 1
    item = dataset[0]
    assert "a.wav" in item["prompt"] and "b.wav" in item["prompt"]
    assert item["chosen"] == "A is cleaner and better balanced."
    assert "rejected" in item


def test_build_dpo_dataset_skips_entries_without_critique_text(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    entry = {
        "songs": [{"path": "a.wav", "features": {}}, {"path": "b.wav", "features": {}}],
        "preferred_index": 0,
        "critique": "",
        "timestamp": "1",
    }
    log_path.write_text(json.dumps(entry) + "\n", encoding="utf-8")

    dataset = build_dpo_dataset(str(log_path))
    assert dataset == []
