# Aamati MCP (`aamati_mcp`)

Local **stdio** MCP server exposing Aamati scoring algorithms plus offline TTS/STT and the voice-outlier loop.

## Install (optional voice stack)

From the repo root with the project venv active:

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
pip install -r requirements-mcp.txt
```

Or use setup helpers:

```bash
./setup.sh --mcp          # if supported
python3 scripts/setup_aamati.py --mcp
```

## Run

```bash
source .venv/bin/activate
python -m aamati_ml.mcp.server
```

## Cursor `mcpServers` example

```json
{
  "mcpServers": {
    "aamati_mcp": {
      "command": "/home/josep/projects/Aamati/.venv/bin/python",
      "args": ["-m", "aamati_ml.mcp.server"],
      "cwd": "/home/josep/projects/Aamati"
    }
  }
}
```

## Tools

| Tool | Purpose |
|------|---------|
| `aamati_score_lyrics` | Rap/vocal lyric craft, clarity, freshness |
| `aamati_score_mix` | Mix quality from WAV path or feature JSON |
| `aamati_preview_mood` | Offline MIDI mood heuristic |
| `aamati_tts_speak` | Pipecat Kokoro TTS (falls back to kokoro-onnx); JSON includes `backend` |
| `aamati_stt_transcribe` | Faster Whisper transcription |
| `aamati_voice_outlier_evaluate` | Listen/repeat phonetic + embedding outlier |
| `aamati_agentic_critique` | STT → lyrics → optional mix/mood → outlier |

All tools return **JSON strings** with `status`: `ok`, `error`, or `unavailable`.

## Environment

| Variable | Default | Meaning |
|----------|---------|---------|
| `AAMATI_WHISPER_MODEL` | `base.en` | Faster Whisper size |
| `AAMATI_EMBEDDING_MODEL` | `~/.semantic_search/models/all-MiniLM-L6-v2` | MiniLM path or hub id |
| `AAMATI_KOKORO_VOICE` | `af_heart` | Kokoro voice id |

Embeddings use backend `auto` (MiniLM if loadable, else deterministic hash). Unit tests force `hash` (no network).

## TTS backends

`aamati_tts_speak` tries **Pipecat** (`pipecat.services.kokoro.tts.KokoroTTSService`) when `pipecat-ai[kokoro]` is installed, then **kokoro-onnx** directly. Successful and unavailable responses include `backend`: `pipecat-kokoro` or `kokoro-onnx`.

## Fallbacks

- TTS/STT report `unavailable` when optional deps or model weights are missing.
- Embeddings fall back to hashed n-grams when `sentence-transformers` or weights are absent.