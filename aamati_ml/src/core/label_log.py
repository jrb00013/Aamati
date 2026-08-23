"""Append-only JSONL log of RLAIF mood auto-labels.

Consumed by MoodLabelModel for self-learning: each entry is a
(features, primary_mood, secondary_mood, source) record produced by the
AI teacher (LLM) or the learned student model / heuristic fallback.
"""

import json
import os


class LabelLog:
    def __init__(self, path: str):
        self.path = path

    def append(self, entry: dict) -> None:
        directory = os.path.dirname(self.path)
        if directory:
            os.makedirs(directory, exist_ok=True)
        with open(self.path, "a", encoding="utf-8") as f:
            f.write(json.dumps(entry) + "\n")

    def read_all(self) -> list:
        if not os.path.exists(self.path):
            return []
        entries = []
        with open(self.path, "r", encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line:
                    entries.append(json.loads(line))
        return entries

    def count(self) -> int:
        return len(self.read_all())
