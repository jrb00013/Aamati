from aamati_ml.src.core.judgment_log import JudgmentLog


def test_append_and_read_all_round_trips(tmp_path):
    log_path = tmp_path / "judgments.jsonl"
    log = JudgmentLog(str(log_path))

    entry = {"songs": [{"path": "a.wav", "features": {"integrated_lufs": -14.0}}],
              "preferred_index": 0, "critique": "clean mix", "timestamp": "2026-08-20T00:00:00"}
    log.append(entry)

    entries = log.read_all()
    assert entries == [entry]


def test_read_all_on_missing_file_returns_empty_list(tmp_path):
    log = JudgmentLog(str(tmp_path / "does_not_exist.jsonl"))
    assert log.read_all() == []


def test_count_matches_number_of_appended_entries(tmp_path):
    log = JudgmentLog(str(tmp_path / "judgments.jsonl"))
    for i in range(3):
        log.append({"songs": [], "preferred_index": 0, "critique": "", "timestamp": str(i)})
    assert log.count() == 3


def test_append_is_additive_across_instances(tmp_path):
    path = str(tmp_path / "judgments.jsonl")
    JudgmentLog(path).append({"songs": [], "preferred_index": 0, "critique": "one", "timestamp": "1"})
    JudgmentLog(path).append({"songs": [], "preferred_index": 0, "critique": "two", "timestamp": "2"})
    assert JudgmentLog(path).count() == 2
