"""CLI: compare two or more songs and report which sounds best.

Usage:
    python3 aamati_ml/compare_songs.py song_a.wav song_b.wav [song_c.mid ...]
"""

import argparse
import datetime
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from aamati_ml.src.core.audio_features import extract_audio_features
from aamati_ml.src.core.mix_quality_scorer import score
from aamati_ml.src.core.critic_router import route_critique
from aamati_ml.src.core.judgment_log import JudgmentLog
from aamati_ml.src.core.emotional_features import extract_emotional_features
from aamati_ml.src.core.emotional_scorer import classify_emotional_character

_AUDIO_EXTENSIONS = {".wav", ".mp3"}
_DEFAULT_LOG_PATH = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "judgments.jsonl"
)


def _extract_features_for(path: str) -> dict:
    ext = os.path.splitext(path)[1].lower()
    if ext in _AUDIO_EXTENSIONS:
        return extract_audio_features(path)
    raise ValueError(
        f"Unsupported file type '{ext}' for {path}. MIDI support reuses the "
        "existing aamati_ml groove/mood pipeline (see aamati_ml/main.py --mode extract)."
    )


def compare(paths: list, log_path: str = _DEFAULT_LOG_PATH, providers: list = None) -> dict:
    songs = []
    for path in paths:
        try:
            features = _extract_features_for(path)
        except Exception as exc:
            print(f"Skipping {path}: {exc}", file=sys.stderr)
            continue
        emotional = extract_emotional_features(path)
        character = classify_emotional_character(emotional["tempo_bpm"], emotional["mode"])
        merged_features = {**features, **emotional, "emotional_character": character["label"]}
        songs.append({"path": path, "features": merged_features, "score": score(merged_features)})

    if len(songs) < 2:
        raise ValueError("Need at least 2 successfully-analyzed songs to compare.")

    verdict = route_critique(
        [{"path": s["path"], "features": s["features"]} for s in songs], providers=providers
    )

    if verdict.available and verdict.preferred_index is not None:
        winner_index = verdict.preferred_index
    else:
        winner_index = max(range(len(songs)), key=lambda i: songs[i]["score"].overall)

    JudgmentLog(log_path).append({
        "songs": [{"path": s["path"], "features": s["features"]} for s in songs],
        "preferred_index": winner_index,
        "critique": verdict.critique,
        "timestamp": datetime.datetime.utcnow().isoformat(),
    })

    return {"songs": songs, "verdict": verdict, "winner_index": winner_index}


def _result_to_json_dict(result: dict) -> dict:
    return {
        "songs": [
            {
                "path": song["path"],
                "score_overall": song["score"].overall,
                "score_breakdown": song["score"].breakdown,
                "emotional_character": song["features"].get("emotional_character", "unknown"),
                "tempo_bpm": song["features"].get("tempo_bpm"),
                "key": song["features"].get("key"),
                "mode": song["features"].get("mode"),
            }
            for song in result["songs"]
        ],
        "winner_index": result["winner_index"],
        "critique": result["verdict"].critique,
        "critic_available": result["verdict"].available,
    }


def main():
    parser = argparse.ArgumentParser(description="Compare songs and pick the best-sounding one.")
    parser.add_argument("paths", nargs="+", help="Paths to WAV/MP3 files to compare")
    parser.add_argument(
        "--provider",
        default=None,
        help="Comma-separated critic provider order, e.g. 'ollama,claude'. Defaults to AAMATI_CRITIC_PROVIDERS env or 'ollama,claude'.",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Print machine-readable JSON to stdout instead of human-readable text (used by the JUCE plugin UI).",
    )
    args = parser.parse_args()

    providers = args.provider.split(",") if args.provider else None

    try:
        result = compare(args.paths, providers=providers)
    except Exception as exc:
        if args.json:
            print(json.dumps({"error": str(exc)}))
            sys.exit(1)
        raise

    if args.json:
        print(json.dumps(_result_to_json_dict(result)))
        return

    for i, song in enumerate(result["songs"]):
        marker = "WINNER" if i == result["winner_index"] else ""
        print(f"\n[{i}] {song['path']} {marker}")
        print(f"    Mix-quality score: {song['score'].overall:.1f}/100")
        for name, value in song["score"].breakdown.items():
            print(f"      {name}: {value:.1f}")
        print(f"    Feel: {song['features'].get('emotional_character', 'unknown')}")

    if result["verdict"].available:
        print(f"\nCritic: {result['verdict'].critique}")
    else:
        print("\n(LLM critic unavailable — ranking is from the mix-quality score only.)")


if __name__ == "__main__":
    main()
