import json

from aamati_ml.src.core.label_log import LabelLog


def test_label_log_append_and_read(tmp_path):
    path = tmp_path / "mood_labels.jsonl"
    log = LabelLog(str(path))
    log.append({"primary_mood": "chill", "path": "a.wav"})
    log.append({"primary_mood": "energetic", "path": "b.wav"})
    entries = log.read_all()
    assert log.count() == 2
    assert entries[0]["primary_mood"] == "chill"
    assert entries[1]["path"] == "b.wav"


def test_label_log_missing_file_is_empty(tmp_path):
    log = LabelLog(str(tmp_path / "missing.jsonl"))
    assert log.read_all() == []
    assert log.count() == 0


def test_label_log_writes_valid_json_lines(tmp_path):
    path = tmp_path / "mood_labels.jsonl"
    LabelLog(str(path)).append({"primary_mood": "dreamy", "confidence": 0.7})
    line = path.read_text(encoding="utf-8").strip()
    assert json.loads(line)["primary_mood"] == "dreamy"
