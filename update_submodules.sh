#!/usr/bin/env bash
# Sync and update third-party submodules to latest stable upstream state:
#   JUCE        — latest semver release tag (e.g. 7.0.x)
#   midifile    — fast-forward default branch (main/master)
#   onnxruntime — latest v-prefixed release tag (e.g. v1.x.x)
#
# Run from anywhere; operates on the repo containing this script.
# After running, submodule pointers in the parent repo may change; commit if desired.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

SUBMODULES=(JUCE midifile onnxruntime)

default_branch() {
	local sm="$1"
	local b
	b="$(git -C "$sm" symbolic-ref refs/remotes/origin/HEAD 2>/dev/null | sed 's@^refs/remotes/origin/@@' || true)"
	if [[ -n "$b" ]]; then
		echo "$b"
		return 0
	fi
	for cand in main master develop; do
		if git -C "$sm" rev-parse -q --verify "refs/remotes/origin/$cand" >/dev/null 2>&1; then
			echo "$cand"
			return 0
		fi
	done
	return 1
}

git_ff_default() {
	local sm="$1"
	local br
	br="$(default_branch "$sm")" || {
		echo "Error: could not determine default branch for $sm" >&2
		return 1
	}
	echo "  Fast-forward origin/$br"
	git -C "$sm" checkout -q "$br"
	git -C "$sm" pull --ff-only origin "$br"
}

echo "==> Submodule sync and init"
git submodule sync --recursive
git submodule update --init --recursive

for sm in "${SUBMODULES[@]}"; do
	if [[ ! -e "$sm/.git" ]]; then
		echo "Warning: $sm is not present or not a submodule; skipping." >&2
		continue
	fi

	echo ""
	echo "==> Updating $sm"
	git -C "$sm" fetch origin --tags --prune

	case "$sm" in
	onnxruntime)
		tag="$(git -C "$sm" tag -l 'v[0-9]*' | sort -V | tail -n1)"
		if [[ -n "$tag" ]]; then
			git -C "$sm" checkout -q "$tag"
			echo "  Checked out stable tag $tag"
		else
			echo "  No v* tags found; using default branch" >&2
			git_ff_default "$sm"
		fi
		;;
	JUCE)
		tag="$(git -C "$sm" tag -l '[0-9]*.[0-9]*.[0-9]*' | sort -V | tail -n1)"
		if [[ -n "$tag" ]]; then
			git -C "$sm" checkout -q "$tag"
			echo "  Checked out stable tag $tag"
		else
			echo "  No semver tags found; using default branch" >&2
			git_ff_default "$sm"
		fi
		;;
	midifile)
		git_ff_default "$sm"
		;;
	esac
done

echo ""
echo "Done. If submodule commits changed, record them in the parent repo with:"
echo "  git add JUCE midifile onnxruntime && git commit -m 'Bump submodules'"
