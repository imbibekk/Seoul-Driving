#!/bin/bash
# Launch the development app in a private game session. The player's
# keyboard takes control at any point along the automated route.
set -euo pipefail
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
python=""
for candidate in python3 python3.13 python3.12 python3.11; do
  if command -v "$candidate" >/dev/null && "$candidate" -c 'import sys; sys.exit(sys.version_info < (3,11))' 2>/dev/null; then
    python="$(command -v "$candidate")"
    break
  fi
done
if [[ -z "$python" ]]; then
  echo "Install Python 3.11 or later to use the local driving tools." >&2
  exit 1
fi
exec "$python" Tools/seoul_agent.py "$@"

