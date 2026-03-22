#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
python3 scripts/setup_aamati.py
python3 scripts/run_aamati.py --full-pipeline
