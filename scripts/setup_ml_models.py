#!/usr/bin/env python3
"""
Copy ONNX models + models_manifest.json into Resources/ for the JUCE build.
Paths must stay in sync with CMakeLists.txt (aamati_ml/ + POST_BUILD copy).
"""

import shutil
from pathlib import Path


def setup_ml_models():
    repo_root = Path(__file__).resolve().parent.parent
    ml_dir = repo_root / "aamati_ml"
    resources_dir = repo_root / "Resources"
    resources_dir.mkdir(exist_ok=True)

    copies = [
        (ml_dir / "models" / "trained" / "groove_mood_model.onnx", resources_dir / "groove_mood_model.onnx"),
        (ml_dir / "models_manifest.json", resources_dir / "models_manifest.json"),
        (ml_dir / "groove_mood_model.pkl", resources_dir / "groove_mood_model.pkl"),
    ]

    for src, dst in copies:
        if src.exists():
            shutil.copy2(src, dst)
            print(f"✅ Copied {src.name} -> {dst}")
        else:
            print(f"⚠️  Missing (optional): {src}")

    models_dir = ml_dir / "ModelClassificationScripts" / "models"
    if models_dir.exists():
        for model_file in models_dir.glob("*.joblib"):
            dst = resources_dir / model_file.name
            shutil.copy2(model_file, dst)
            print(f"✅ Copied {model_file.name} to Resources folder")

    print("\n🎵 ML models setup complete.")
    print("CMake also copies ONNX + manifest next to the built binary under Resources/.")


if __name__ == "__main__":
    setup_ml_models()
