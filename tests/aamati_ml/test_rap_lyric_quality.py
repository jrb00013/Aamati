from aamati_ml.src.core.rap_lyric_quality import evaluate_and_flag, extract_lyric_features, score
from aamati_ml.src.core.rap_lyric_finetune import (
    log_preference,
    load_weights,
    save_weights,
    update_weights_from_log,
)

STRONG = """
Midnight ledger, I balance the pain in the margins
Heart still open but the door got a bargain
Came back home with the quiet I can't name
Not okay, but I'm building the flame without the fame
"""

CRINGE = """
Money XO, let's get it
Play that shit, play that shit
I am a McFly, you're on the way list
For the squad pussy, that's just how it ends
"""


def test_strong_scores_higher_than_cringe():
    assert score(STRONG).overall > score(CRINGE).overall


def test_cringe_flags_needs_rewrite():
    r = score(CRINGE)
    assert "cringe_cliches" in r.flags or "needs_rewrite" in r.flags
    assert r.breakdown["anti_cringe"] < r.breakdown.get("craft", 100) + 40


def test_features_bounded():
    f = extract_lyric_features(STRONG)
    assert f["type_token_ratio"] > 0
    assert 0 <= f["filler_ratio"] <= 1


def test_evaluate_and_flag_has_priorities():
    out = evaluate_and_flag(CRINGE)
    assert "rewrite_priorities" in out and out["overall"] >= 0


def test_finetune_updates_weights(tmp_path):
    log = tmp_path / "j.jsonl"
    log_preference(str(log), lyrics_a=STRONG, lyrics_b=CRINGE, preferred_index=0, critique="A is sharper.")
    log_preference(str(log), lyrics_a=CRINGE, lyrics_b=STRONG, preferred_index=1, critique="B wins.")
    w = update_weights_from_log(str(log), lr=0.2)
    path = tmp_path / "w.json"
    save_weights(w, str(path))
    loaded = load_weights(str(path))
    assert set(loaded) == {"craft", "clarity", "freshness", "anti_cringe"}
    # After preferring STRONG twice, anti_cringe or freshness should stay meaningful
    assert loaded["anti_cringe"] > 0.2
