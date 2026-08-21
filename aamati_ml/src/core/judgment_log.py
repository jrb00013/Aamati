"""Append-only JSONL log of song-comparison judgments.

This is the preference dataset consumed later by the reward model
(reward_model.py) and the RL fine-tune script (rl_finetune.py).
"""

import json
import os


class JudgmentLog:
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
