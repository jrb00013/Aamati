#!/usr/bin/env bash
# Same behavior as update_submodules.sh (pull latest stable submodule revisions).

set -euo pipefail
exec "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/update_submodules.sh" "$@"
