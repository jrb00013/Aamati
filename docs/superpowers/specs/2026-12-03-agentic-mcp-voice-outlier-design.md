# Agentic Aamati MCP + Voice Outlier — Design

**Date:** 2026-12-03  
**Status:** Approved for implementation (user: finish, test, merge)

## Goal

Expose Aamati’s music-intelligence algorithms to agents via a local **stdio MCP server**, mixed with **local TTS/STT** (Pipecat Kokoro + Faster Whisper) and a **voice outlier** loop for listen → repeat → phonetic evaluation. Use **small local embeddings** (`all-MiniLM-L6-v2`) for semantic alignment of reference vs. repeat transcripts.

## Non-goals

- Remote LiveKit cloud rooms as a hard dependency (optional later).
- Shipping multi-GB model weights in-repo.
- Replacing the JUCE plugin realtime path.

## Stack

| Piece | Choice |
|-------|--------|
| MCP | FastMCP (`aamati_mcp`), stdio |
| TTS | **Pipecat Kokoro** (`pipecat-ai[kokoro]` / `KokoroTTSService`), offline; `kokoro-onnx` direct fallback |
| STT | Faster Whisper (`base.en` / env override), offline |
| Embeddings | `sentence-transformers/all-MiniLM-L6-v2` (or `AAMATI_EMBEDDING_MODEL` local path); hashed n-gram fallback for CI |
| Algorithms | Existing `rap_lyric_quality`, `mix_quality_scorer`, `preview_mood`, audio features |

## Tools

1. `aamati_score_lyrics` — craft/clarity/freshness/anti-cringe  
2. `aamati_score_mix` — mix quality from audio path or feature dict  
3. `aamati_preview_mood` — MIDI mood heuristic  
4. `aamati_tts_speak` — synthesize reference audio (WAV path)  
5. `aamati_stt_transcribe` — transcribe WAV/MP3  
6. `aamati_voice_outlier_evaluate` — listen/repeat phonetic + embedding outlier report  
7. `aamati_agentic_critique` — STT → lyric score → optional mix/mood → outlier vs reference text  

## Voice outlier

Inputs: `reference_text` and/or `reference_audio`, `repeat_audio` (required).  
Pipeline: STT(repeat) [+ STT(reference if needed)] → phonetic token distance → MiniLM cosine → lyric intelligibility flags → `outlier_score` + coaching notes.

## Fallbacks

Heavy models optional. Deterministic phonetic + hashed embeddings keep unit tests network-free. TTS/STT raise clear `backend_unavailable` JSON when engines missing.
