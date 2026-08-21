"""Manual DPO fine-tune of a small local LM using logged critic judgments
as preference pairs.

Run manually (never called from compare_songs.py or CI):
    python3 -m aamati_ml.src.models.rl_finetune \
        --log-path data/judgments.jsonl \
        --base-model <hf-model-id> \
        --output-dir aamati_ml/models/trained/critic_dpo

Requires enough logged comparisons (see MIN_ENTRIES) to be worth running.
"""

import argparse
import json
import os

from ..core.judgment_log import JudgmentLog

MIN_ENTRIES = 20


def build_dpo_dataset(log_path: str) -> list:
    """Turn logged judgments into DPO-style {prompt, chosen, rejected} triples.

    Pure function, no ML deps — this is what's unit tested; the training
    loop below imports trl/transformers lazily so importing this module
    doesn't require those heavy deps.
    """
    dataset = []
    for entry in JudgmentLog(log_path).read_all():
        critique = entry.get("critique", "").strip()
        if not critique:
            continue
        songs = entry["songs"]
        preferred = entry["preferred_index"]
        rejected_index = 1 - preferred if len(songs) == 2 else (preferred + 1) % len(songs)

        prompt = "Which of these songs sounds better?\n" + "\n".join(
            f"- {song['path']}: {json.dumps(song['features'])}" for song in songs
        )
        rejected_text = (
            f"{songs[rejected_index]['path']} sounds better." if len(songs) > 1 else ""
        )
        dataset.append({"prompt": prompt, "chosen": critique, "rejected": rejected_text})
    return dataset


def run_dpo_finetune(log_path: str, base_model: str, output_dir: str) -> None:
    entries = JudgmentLog(log_path).read_all()
    if len(entries) < MIN_ENTRIES:
        raise ValueError(
            f"Need at least {MIN_ENTRIES} logged judgments to fine-tune, "
            f"found {len(entries)}. Keep running compare_songs.py first."
        )

    dataset_rows = build_dpo_dataset(log_path)
    if not dataset_rows:
        raise ValueError("No usable (critique-bearing) judgments found to build a DPO dataset from.")

    # Heavy deps imported lazily so this module stays importable/testable
    # without transformers/trl/peft installed.
    from datasets import Dataset
    from transformers import AutoModelForCausalLM, AutoTokenizer
    from trl import DPOConfig, DPOTrainer

    tokenizer = AutoTokenizer.from_pretrained(base_model)
    model = AutoModelForCausalLM.from_pretrained(base_model)
    train_dataset = Dataset.from_list(dataset_rows)

    config = DPOConfig(output_dir=output_dir, num_train_epochs=1, per_device_train_batch_size=1)
    trainer = DPOTrainer(model=model, args=config, train_dataset=train_dataset, tokenizer=tokenizer)
    trainer.train()
    trainer.save_model(output_dir)


def main():
    parser = argparse.ArgumentParser(description="Manually DPO fine-tune the critic model.")
    parser.add_argument("--log-path", default=os.path.join("data", "judgments.jsonl"))
    parser.add_argument("--base-model", required=True)
    parser.add_argument("--output-dir", required=True)
    args = parser.parse_args()
    run_dpo_finetune(args.log_path, args.base_model, args.output_dir)


if __name__ == "__main__":
    main()
