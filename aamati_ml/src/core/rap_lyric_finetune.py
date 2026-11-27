"""Finetune loop for rap lyric quality weights (preference log → weight update).

This does **not** train a neural LM by default. It updates the deterministic
scorer weights in `rap_lyric_quality.DEFAULT_WEIGHTS` from pairwise judgments
(human or LLM critic), and can also emit DPO triples for optional LM fine-tune
via `aamati_ml.src.models.rl_finetune.build_dpo_dataset` style prompts.

Flow:
  1. score(lyrics_a), score(lyrics_b)
  2. log_preference(preferred, rejected, critique) → JSONL
  3. update_weights_from_log() nudges dimension weights so preferred wins more often
  4. save_weights / load_weights for Calliope to import
"""

from __future__ import annotations

import json
import os
from copy import deepcopy
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

try:
    from .judgment_log import JudgmentLog
    from .rap_lyric_quality import DEFAULT_WEIGHTS, LyricScoreResult, score
except ImportError:  # loaded via importlib (Calliope) without package context
    from judgment_log import JudgmentLog  # type: ignore
    from rap_lyric_quality import DEFAULT_WEIGHTS, LyricScoreResult, score  # type: ignore

MIN_PAIRS = 5
DEFAULT_WEIGHTS_PATH = os.path.join("data", "rap_lyric_weights.json")
DEFAULT_LOG_PATH = os.path.join("data", "rap_lyric_judgments.jsonl")


def log_preference(
    log_path: str,
    *,
    lyrics_a: str,
    lyrics_b: str,
    preferred_index: int,
    critique: str = "",
    track_id: str | None = None,
    meta: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Append a preference pair. preferred_index is 0 or 1."""
    if preferred_index not in (0, 1):
        raise ValueError("preferred_index must be 0 or 1")
    sa = score(lyrics_a)
    sb = score(lyrics_b)
    entry = {
        "kind": "rap_lyric",
        "timestamp": datetime.now(timezone.utc).isoformat(),
        "track_id": track_id,
        "preferred_index": preferred_index,
        "critique": critique,
        "songs": [
            {"path": "lyrics_a", "lyrics": lyrics_a, "features": sa.features, "score": sa.to_dict()},
            {"path": "lyrics_b", "lyrics": lyrics_b, "features": sb.features, "score": sb.to_dict()},
        ],
        "meta": meta or {},
    }
    JudgmentLog(log_path).append(entry)
    return entry


def _dimension_gaps(preferred: LyricScoreResult, rejected: LyricScoreResult) -> dict[str, float]:
    """Positive gap => preferred already stronger on that dim."""
    return {
        k: float(preferred.breakdown.get(k, 0.0) - rejected.breakdown.get(k, 0.0))
        for k in ("craft", "clarity", "freshness", "anti_cringe")
    }


def update_weights_from_log(
    log_path: str,
    *,
    base_weights: dict[str, float] | None = None,
    lr: float = 0.08,
    max_entries: int | None = None,
) -> dict[str, float]:
    """Nudge weights so dimensions that separate preferred vs rejected grow.

    If the scorer already prefers the winner, gaps reinforce those dims.
    If the scorer disagrees with the human/LLM pick, boost dims where the
    preferred text was stronger anyway (and mildly shrink the rest).
    """
    weights = deepcopy(base_weights or DEFAULT_WEIGHTS)
    entries = JudgmentLog(log_path).read_all()
    if max_entries is not None:
        entries = entries[-max_entries:]
    lyric_entries = [e for e in entries if e.get("kind") == "rap_lyric" or "lyrics" in e.get("songs", [{}])[0]]
    if len(lyric_entries) < 1:
        return weights

    for entry in lyric_entries:
        songs = entry["songs"]
        pref_i = int(entry["preferred_index"])
        rej_i = 1 - pref_i
        pref_text = songs[pref_i].get("lyrics") or ""
        rej_text = songs[rej_i].get("lyrics") or ""
        if not pref_text or not rej_text:
            continue
        pref = score(pref_text, weights=weights)
        rej = score(rej_text, weights=weights)
        gaps = _dimension_gaps(pref, rej)
        agrees = pref.overall >= rej.overall
        for dim, gap in gaps.items():
            if agrees:
                # reinforce dims that already explain the win
                weights[dim] = max(0.2, weights[dim] + lr * max(0.0, gap) / 100.0)
            else:
                # scorer wrong: boost dims where preferred was still stronger; shrink where rejected won
                weights[dim] = max(0.2, weights[dim] + lr * (gap / 100.0))
    # normalize mean weight to 1.0 so overall scale stays comparable
    mean = sum(weights.values()) / len(weights)
    if mean > 0:
        weights = {k: v / mean for k, v in weights.items()}
    return weights


def save_weights(weights: dict[str, float], path: str = DEFAULT_WEIGHTS_PATH) -> str:
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "updated_at": datetime.now(timezone.utc).isoformat(),
        "weights": weights,
    }
    Path(path).write_text(json.dumps(payload, indent=2), encoding="utf-8")
    return path


def load_weights(path: str = DEFAULT_WEIGHTS_PATH) -> dict[str, float]:
    p = Path(path)
    if not p.is_file():
        return deepcopy(DEFAULT_WEIGHTS)
    data = json.loads(p.read_text(encoding="utf-8"))
    w = data.get("weights", data)
    return {**DEFAULT_WEIGHTS, **{k: float(v) for k, v in w.items() if k in DEFAULT_WEIGHTS}}


def build_lyric_dpo_dataset(log_path: str) -> list[dict[str, str]]:
    """DPO triples for optional LM fine-tune (critique as chosen)."""
    rows = []
    for entry in JudgmentLog(log_path).read_all():
        if entry.get("kind") not in (None, "rap_lyric") and "lyrics" not in entry.get("songs", [{}])[0]:
            continue
        critique = (entry.get("critique") or "").strip()
        if not critique:
            continue
        songs = entry["songs"]
        pref = int(entry["preferred_index"])
        rej = 1 - pref
        prompt = (
            "Which lyrics are better for a rap song?\n"
            f"A:\n{songs[0].get('lyrics', '')}\n\nB:\n{songs[1].get('lyrics', '')}\n"
        )
        rows.append(
            {
                "prompt": prompt,
                "chosen": critique,
                "rejected": f"Version {chr(ord('A') + rej)} is better.",
            }
        )
    return rows


def run_weight_finetune(
    log_path: str = DEFAULT_LOG_PATH,
    weights_path: str = DEFAULT_WEIGHTS_PATH,
    *,
    lr: float = 0.08,
) -> dict[str, float]:
    """Load log → update weights → save. Raises if too few pairs."""
    n = sum(1 for e in JudgmentLog(log_path).read_all() if e.get("kind") == "rap_lyric")
    if n < MIN_PAIRS:
        raise ValueError(
            f"Need at least {MIN_PAIRS} rap_lyric judgments to finetune weights, found {n}."
        )
    base = load_weights(weights_path)
    updated = update_weights_from_log(log_path, base_weights=base, lr=lr)
    save_weights(updated, weights_path)
    return updated
