#!/usr/bin/env python3
"""Headless MIDI mood preview.

Parse a Standard MIDI file with the stdlib and label it with the same
offline heuristic the training pipeline uses when no model is loaded.
No ONNX, torch, pretty_midi, or model download.

Usage:
    python3 -m aamati_ml.preview_mood path/to/file.mid
    python3 aamati_ml/preview_mood.py path/to/file.mid
"""

from __future__ import annotations

import argparse
import json
import os
import sys

_REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from aamati_ml.src.core.rlaif_labeler import MOODS, heuristic_mood_from_features

# Microseconds per quarter note when the file never sets a tempo (120 BPM).
_DEFAULT_TEMPO_US = 500_000


def preview_mood(midi_path: str) -> dict:
    """Return JSON-ready features, mood label, and reason for one MIDI file."""
    features = extract_preview_features(midi_path)
    # Call the heuristic directly. auto_label_mood treats an empty provider
    # list as "use defaults" and will try Ollama/Claude.
    label = heuristic_mood_from_features(features)
    if label.primary not in MOODS:
        raise ValueError(f"heuristic returned an unknown mood: {label.primary}")
    reason = label.reason or (
        f"Offline heuristic labeled this {label.primary} from the extracted groove features."
    )
    return {
        "path": midi_path,
        "features": features,
        "mood": label.primary,
        "reason": reason,
    }


def extract_preview_features(midi_path: str) -> dict:
    """Groove features the heuristic actually reads, plus note_count.

    `energy` stays 0.0, matching FeatureExtractor when the energy model file
    is missing. Tempo, density, and dynamic range are computed from the MIDI
    note list the same way extract_basic_features does.
    """
    with open(midi_path, "rb") as handle:
        data = handle.read()
    notes, tempos, max_tick, division = _parse_smf(data)
    if len(notes) < 2:
        raise ValueError(f"Not enough notes in {midi_path} for feature extraction.")

    tempo_map = _tempo_map(tempos)
    end_tick = max(max_tick, max(note[1] for note in notes))
    end_seconds = _tick_to_seconds(end_tick, tempo_map, division)
    velocities = [note[2] for note in notes]
    dynamic_range = float(max(velocities) - min(velocities))
    if dynamic_range < 1e-3:
        dynamic_range = _population_std([float(v) for v in velocities])

    explicit_bpm = [60_000_000 / us for _tick, us in tempos if us > 0]
    tempo = sum(explicit_bpm) / len(explicit_bpm) if explicit_bpm else 120.0
    density = (len(notes) / end_seconds) if end_seconds > 0 else 0.0
    return {
        "tempo": round(tempo, 4),
        "density": round(density, 4),
        "dynamic_range": round(dynamic_range, 4),
        "energy": 0.0,
        "note_count": len(notes),
    }


def _parse_smf(data: bytes):
    if len(data) < 14 or data[:4] != b"MThd":
        raise ValueError("not a Standard MIDI file (missing MThd header)")
    header_len = int.from_bytes(data[4:8], "big")
    if header_len < 6 or len(data) < 8 + header_len:
        raise ValueError("truncated MIDI header")
    fmt = int.from_bytes(data[8:10], "big")
    ntrks = int.from_bytes(data[10:12], "big")
    division = int.from_bytes(data[12:14], "big")
    if fmt not in (0, 1):
        raise ValueError(f"MIDI format {fmt} is not supported")
    if division & 0x8000:
        raise ValueError("SMPTE MIDI time division is not supported")
    if division == 0:
        raise ValueError("MIDI division is 0")

    offset = 8 + header_len
    notes = []
    tempos = []
    max_tick = 0
    for track_index in range(ntrks):
        if offset + 8 > len(data) or data[offset : offset + 4] != b"MTrk":
            raise ValueError(f"missing MTrk chunk for track {track_index}")
        length = int.from_bytes(data[offset + 4 : offset + 8], "big")
        start = offset + 8
        end = start + length
        if end > len(data):
            raise ValueError("truncated MIDI track")
        track_notes, track_tempos, track_end = _parse_track(data[start:end])
        notes.extend(track_notes)
        tempos.extend(track_tempos)
        max_tick = max(max_tick, track_end)
        offset = end
    return notes, tempos, max_tick, division


def _parse_track(track: bytes):
    """Return (notes, tempos, end_tick).

    notes are (start_tick, end_tick, velocity, pitch). Unmatched note-ons are
    closed at the last tick in the track.
    """
    index = 0
    end = len(track)
    tick = 0
    running = None
    open_notes = {}
    notes = []
    tempos = []

    def close_at(channel: int, pitch: int, end_tick: int) -> None:
        stack = open_notes.get((channel, pitch))
        if not stack:
            return
        start_tick, velocity = stack.pop(0)
        if end_tick < start_tick:
            end_tick = start_tick
        notes.append((start_tick, end_tick, velocity, pitch))

    while index < end:
        delta, index = _read_vlq(track, index, end)
        tick += delta
        if index >= end:
            raise ValueError("truncated MIDI event")
        status = track[index]
        if status < 0x80:
            if running is None:
                raise ValueError("MIDI running status used before a status byte")
            status = running
        else:
            index += 1
            running = status if status < 0xF0 else None

        if status == 0xFF:
            if index >= end:
                raise ValueError("truncated MIDI meta event")
            meta_type = track[index]
            index += 1
            length, index = _read_vlq(track, index, end)
            if index + length > end:
                raise ValueError("truncated MIDI meta payload")
            payload = track[index : index + length]
            index += length
            if meta_type == 0x51 and length == 3:
                us = int.from_bytes(payload, "big")
                if us > 0:
                    tempos.append((tick, us))
            elif meta_type == 0x2F:
                break
            continue

        if status in (0xF0, 0xF7):
            length, index = _read_vlq(track, index, end)
            if index + length > end:
                raise ValueError("truncated MIDI sysex")
            index += length
            continue

        kind = status & 0xF0
        channel = status & 0x0F
        if kind in (0xC0, 0xD0):
            nbytes = 1
        elif kind in (0x80, 0x90, 0xA0, 0xB0, 0xE0):
            nbytes = 2
        else:
            raise ValueError(f"unsupported MIDI status 0x{status:02X}")
        if index + nbytes > end:
            raise ValueError("truncated MIDI channel event")
        data_bytes = track[index : index + nbytes]
        index += nbytes

        if kind == 0x80 or (kind == 0x90 and data_bytes[1] == 0):
            close_at(channel, data_bytes[0], tick)
        elif kind == 0x90:
            open_notes.setdefault((channel, data_bytes[0]), []).append((tick, data_bytes[1]))

    for (_channel, pitch), stack in open_notes.items():
        for start_tick, velocity in stack:
            notes.append((start_tick, tick, velocity, pitch))
    return notes, tempos, tick


def _read_vlq(buf: bytes, index: int, end: int) -> tuple:
    value = 0
    for _ in range(4):
        if index >= end:
            raise ValueError("truncated MIDI variable-length quantity")
        byte = buf[index]
        index += 1
        value = (value << 7) | (byte & 0x7F)
        if not byte & 0x80:
            return value, index
    raise ValueError("MIDI variable-length quantity is too long")


def _tempo_map(tempos: list) -> list:
    collapsed = []
    for tick, us in sorted(tempos):
        if us <= 0:
            continue
        if collapsed and collapsed[-1][0] == tick:
            collapsed[-1] = (tick, us)
        else:
            collapsed.append((tick, us))
    if not collapsed or collapsed[0][0] != 0:
        collapsed.insert(0, (0, _DEFAULT_TEMPO_US))
    return collapsed


def _tick_to_seconds(tick: int, tempo_map: list, division: int) -> float:
    if tick <= 0:
        return 0.0
    seconds = 0.0
    for i, (start_tick, us) in enumerate(tempo_map):
        next_tick = tempo_map[i + 1][0] if i + 1 < len(tempo_map) else None
        if tick <= start_tick:
            break
        segment_end = tick if next_tick is None or tick < next_tick else next_tick
        seconds += (segment_end - start_tick) * (us / division) / 1_000_000.0
        if next_tick is None or tick <= next_tick:
            if next_tick is None or tick < next_tick:
                break
    return seconds


def _population_std(values: list) -> float:
    count = len(values)
    if count == 0:
        return 0.0
    mean = sum(values) / count
    return (sum((value - mean) ** 2 for value in values) / count) ** 0.5


def main(argv: list | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Preview a MIDI file's mood without training models or building the plugin."
    )
    parser.add_argument("midi_path", help="Path to a .mid or .midi file")
    args = parser.parse_args(argv)
    try:
        result = preview_mood(args.midi_path)
    except (OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
