"""Headless mood preview on a generated MIDI fixture (no copyrighted songs)."""

import json
import subprocess
import sys
from pathlib import Path

from aamati_ml.preview_mood import preview_mood
from aamati_ml.src.core.rlaif_labeler import MOODS

_REPO_ROOT = Path(__file__).resolve().parents[2]


def _vlq(value: int) -> bytes:
    chunks = [value & 0x7F]
    value >>= 7
    while value:
        chunks.append((value & 0x7F) | 0x80)
        value >>= 7
    return bytes(reversed(chunks))


def _smf(events: bytes, division: int = 480) -> bytes:
    header = (
        b"MThd"
        + (6).to_bytes(4, "big")
        + (0).to_bytes(2, "big")
        + (1).to_bytes(2, "big")
        + division.to_bytes(2, "big")
    )
    track = b"MTrk" + len(events).to_bytes(4, "big") + events
    return header + track


def _tempo_event(bpm: int) -> bytes:
    microseconds = int(60_000_000 / bpm)
    return bytes([0x00, 0xFF, 0x51, 0x03]) + microseconds.to_bytes(3, "big")


def _slow_sparse_midi() -> bytes:
    """60 BPM, two notes. The second note-on and note-off use running status."""
    events = bytearray()
    events += _tempo_event(60)
    events += bytes([0x00, 0x90, 60, 40])
    events += _vlq(480) + bytes([67, 50])
    events += _vlq(480) + bytes([0x80, 60, 0])
    events += _vlq(0) + bytes([67, 0])
    events += bytes([0x00, 0xFF, 0x2F, 0x00])
    return _smf(bytes(events))


def _fast_dense_midi() -> bytes:
    """160 BPM, ten short notes so density clears the energetic threshold."""
    events = bytearray()
    events += _tempo_event(160)
    for index in range(10):
        events += (_vlq(0) if index == 0 else _vlq(10)) + bytes([0x90, 60, 100])
        events += _vlq(1) + bytes([0x80, 60, 0])
    events += bytes([0x00, 0xFF, 0x2F, 0x00])
    return _smf(bytes(events))


def test_preview_cli_labels_tiny_fixture(tmp_path):
    midi_path = tmp_path / "tiny_preview.mid"
    midi_path.write_bytes(_slow_sparse_midi())
    assert midi_path.stat().st_size < 80

    proc = subprocess.run(
        [sys.executable, "-m", "aamati_ml.preview_mood", str(midi_path)],
        cwd=_REPO_ROOT,
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, proc.stderr
    assert proc.stderr == ""
    payload = json.loads(proc.stdout)
    assert payload["mood"] in MOODS
    assert payload["mood"] == "chill"
    assert payload["features"]["tempo"] == 60.0
    assert payload["features"]["density"] == 1.0
    assert payload["features"]["note_count"] == 2
    assert payload["features"]["energy"] == 0.0
    assert isinstance(payload["reason"], str) and payload["reason"]
    assert "chill" in payload["reason"]


def test_preview_fast_dense_fixture_is_energetic(tmp_path):
    midi_path = tmp_path / "fast_preview.mid"
    midi_path.write_bytes(_fast_dense_midi())
    payload = preview_mood(str(midi_path))
    assert payload["mood"] in MOODS
    assert payload["mood"] == "energetic"
    assert payload["features"]["tempo"] == 160.0
    assert payload["features"]["note_count"] == 10
    assert payload["features"]["density"] > 20
    assert "energetic" in payload["reason"]
