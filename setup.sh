#!/usr/bin/env bash
# One-shot setup for Aamati: Python ML deps, git submodules, and the CMake/JUCE
# plugin + Standalone build. Pass --run to also launch the built Standalone app
# afterward.
#
# Usage:
#   ./setup.sh          # install deps, pull submodules, build everything
#   ./setup.sh --run    # same, then launch the built Standalone app
#   ./setup.sh --mcp    # also install requirements-mcp.txt into .venv (stdio MCP + voice)

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO_ROOT"

RUN_AFTER_BUILD=0
INSTALL_MCP=0
for arg in "$@"; do
    case "$arg" in
        --run)
            RUN_AFTER_BUILD=1
            ;;
        --mcp)
            INSTALL_MCP=1
            ;;
        -h|--help)
            echo "Usage: ./setup.sh [--run] [--mcp]"
            echo "  --run   Launch the built Standalone app after setup completes."
            echo "  --mcp   pip install -r requirements-mcp.txt into .venv (optional voice MCP)."
            exit 0
            ;;
        *)
            echo "Unknown argument: $arg" >&2
            echo "Usage: ./setup.sh [--run] [--mcp]" >&2
            exit 1
            ;;
    esac
done

step() {
    echo ""
    echo "=== $1 ==="
}

require_command() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "Missing required command: $1" >&2
        echo "$2" >&2
        exit 1
    fi
}

step "Checking prerequisites"
require_command python3 "Install Python 3 first (e.g. 'sudo apt install python3')."
require_command cmake "Install CMake first (e.g. 'sudo apt install cmake') or see docs/COMMANDS.md."
require_command git "Install git first (e.g. 'sudo apt install git')."

step "Syncing and updating git submodules (JUCE, onnxruntime, midifile)"
if [ -f "$REPO_ROOT/update_submodules.sh" ]; then
    bash "$REPO_ROOT/update_submodules.sh"
else
    git submodule update --init --recursive
fi

step "Installing Python ML dependencies"
SETUP_MCP_ARGS=()
if [ "$INSTALL_MCP" -eq 1 ]; then
    SETUP_MCP_ARGS+=(--mcp)
fi
python3 scripts/setup_aamati.py "${SETUP_MCP_ARGS[@]}"

step "Configuring CMake build (Release)"
cmake -B build -S . \
    -DJUCE_APPLICATION_NAME="Aamati" \
    -DJUCE_ENABLE_MODULE_SOURCE_GROUPS=ON \
    -DJUCE_BUILD_VST3_PLUGIN=ON \
    -DJUCE_BUILD_PLUGIN_STANDALONE=ON \
    -DCMAKE_BUILD_TYPE=Release

step "Building Aamati (plugin + Standalone + Studio)"
cmake --build build --config Release --parallel

STANDALONE_BIN="$REPO_ROOT/build/Aamati_artefacts/Standalone/Aamati"

step "Setup complete"
echo "Standalone binary: $STANDALONE_BIN"
echo "VST3 plugin:       $REPO_ROOT/build/Aamati_artefacts/VST3/Aamati.vst3"
echo ""
echo "Try the AI Music Critic from the command line too:"
echo "  python3 aamati_ml/compare_songs.py song_a.wav song_b.wav"

if [ "$RUN_AFTER_BUILD" -eq 1 ]; then
    step "Launching Aamati Standalone"
    if [ -x "$STANDALONE_BIN" ]; then
        "$STANDALONE_BIN"
    else
        echo "Standalone binary not found or not executable at: $STANDALONE_BIN" >&2
        exit 1
    fi
fi
