"""Small local embedding similarity for phonetic / listen-repeat evaluation."""

from aamati_ml.mcp.voice.embeddings import LocalTextEmbedder, cosine_similarity


def test_hashed_fallback_is_deterministic():
    emb = LocalTextEmbedder(backend="hash", dim=64)
    a = emb.embed("midnight ledger balance the pain")
    b = emb.embed("midnight ledger balance the pain")
    assert a == b
    assert len(a) == 64


def test_similar_lyrics_score_higher_than_unrelated():
    emb = LocalTextEmbedder(backend="hash", dim=128)
    ref = "Midnight ledger, I balance the pain in the margins"
    close = "midnight ledger i balance the pain in the margins"
    far = "brand new spaceship money xo let's get it"
    s_close = cosine_similarity(emb.embed(ref), emb.embed(close))
    s_far = cosine_similarity(emb.embed(ref), emb.embed(far))
    assert s_close > s_far
