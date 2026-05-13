# Calliope integration (Team Deepiri)

[Deepiri Calliope](https://github.com/Team-Deepiri/deepiri-calliope) clones this repository in its API container and exposes `AamatiBridge`, which loads `aamati_ml/src/utils/mood_mappings.py` when present for shared categorical vocabulary with groove tooling.

For local development, set `AAMATI_ROOT` to your `aamati_ml` directory. The Calliope deterministic engine (`/v1/music/analyze`) is separate from Aamati ML training pipelines; prompts sent to LLMs may reference mood labels when the bridge loads successfully.
