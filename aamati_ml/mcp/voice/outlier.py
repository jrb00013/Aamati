"""Listen-and-repeat outlier: STT + phonetic + embeddings + lyric flags."""

from __future__ import annotations

from typing import Any

from aamati_ml.mcp.voice.embeddings import LocalTextEmbedder, cosine_similarity
from aamati_ml.mcp.voice.phonetic import phonetic_token_distance, token_sequence_ratio
from aamati_ml.mcp.voice.stt import FasterWhisperSTT, SpeechToText
from aamati_ml.src.core import rap_lyric_quality


def evaluate_voice_outlier(
    *,
    repeat_audio: str,
    reference_text: str | None = None,
    reference_audio: str | None = None,
    embedding_backend: str = "hash",
    stt: SpeechToText | None = None,
) -> dict[str, Any]:
    if not repeat_audio:
        return {"status": "error", "message": "repeat_audio is required"}

    stt_impl = stt or FasterWhisperSTT()
    repeat_stt = stt_impl.transcribe(repeat_audio)
    if repeat_stt.get("status") != "ok":
        return {**repeat_stt, "stage": "stt_repeat"}

    repeat_text = repeat_stt.get("text", "")
    ref_text = (reference_text or "").strip()

    if not ref_text and reference_audio:
        ref_stt = stt_impl.transcribe(reference_audio)
        if ref_stt.get("status") == "ok":
            ref_text = ref_stt.get("text", "")
        elif not reference_text:
            return {**ref_stt, "stage": "stt_reference"}

    if not ref_text:
        return {"status": "error", "message": "reference_text or reference_audio required"}

    embedder = LocalTextEmbedder(backend=embedding_backend, dim=128)
    emb_sim = cosine_similarity(embedder.embed(ref_text), embedder.embed(repeat_text))
    grapheme_sim = token_sequence_ratio(ref_text, repeat_text)
    phonetic_dist = phonetic_token_distance(ref_text, repeat_text)

    lyric_repeat = rap_lyric_quality.score(repeat_text)
    lyric_ref = rap_lyric_quality.score(ref_text)

    # Higher outlier_score = worse match (phonetic miss + semantic drift + low grapheme)
    phonetic_component = phonetic_dist
    semantic_component = _clamp01(1.0 - emb_sim)
    grapheme_component = _clamp01(1.0 - grapheme_sim)
    outlier_score = _clamp01(
        0.45 * phonetic_component + 0.35 * semantic_component + 0.20 * grapheme_component
    )

    notes: list[str] = []
    if phonetic_dist > 0.35:
        notes.append("Consonant skeleton diverges — check stressed syllables and word endings.")
    if emb_sim < 0.55:
        notes.append("Semantic alignment low — you may be paraphrasing or missing hook words.")
    if grapheme_sim < 0.5:
        notes.append("Word sequence differs — listen again for line order and filler words.")
    for flag in lyric_repeat.flags:
        if flag not in lyric_ref.flags:
            notes.append(f"Repeat adds lyric issue: {flag}")

    return {
        "status": "ok",
        "reference_text": ref_text,
        "repeat_text": repeat_text,
        "embedding_similarity": round(emb_sim, 4),
        "grapheme_similarity": round(grapheme_sim, 4),
        "phonetic_distance": round(phonetic_dist, 4),
        "outlier_score": round(outlier_score, 4),
        "lyric_repeat": lyric_repeat.to_dict(),
        "lyric_reference": lyric_ref.to_dict(),
        "coaching_notes": notes,
        "embedding_backend": embedder.resolved_backend,
    }


def _clamp01(x: float) -> float:
    return max(0.0, min(1.0, x))