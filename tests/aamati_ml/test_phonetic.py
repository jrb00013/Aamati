from aamati_ml.mcp.voice.phonetic import (
    grapheme_tokens,
    phonetic_token_distance,
    phonetic_tokens,
    token_sequence_ratio,
)


def test_grapheme_tokens_normalize_punctuation():
    tokens = grapheme_tokens("Midnight, LEDGER — balance!")
    assert "midnight" in tokens
    assert "ledger" in tokens


def test_phonetic_skeleton_stable():
    a = phonetic_tokens("ledger balance")
    b = phonetic_tokens("ledger balance")
    assert a == b


def test_similar_lines_lower_phonetic_distance():
    ref = "midnight ledger balance the pain"
    close = "midnight ledger balance tha pain"
    far = "spaceship money flex new brand"
    assert phonetic_token_distance(ref, close) < phonetic_token_distance(ref, far)


def test_token_sequence_ratio():
    assert token_sequence_ratio("hello world", "hello world") == 1.0
    assert token_sequence_ratio("hello", "goodbye") < 0.5