#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
if [[ ! -x ./MageBros_Launcher ]]; then
    echo 'Linux executable not found. Run build_linux.sh from the source project first.' >&2
    exit 1
fi
exec ./MageBros_Launcher "$@"
