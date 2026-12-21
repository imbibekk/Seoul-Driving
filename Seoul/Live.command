#!/bin/bash
# Open an optional local feed. Existing credentials are read only by the companion.
set -euo pipefail
cd "$(dirname "$0")"
exec "${PYTHON:-/usr/bin/python3}" -B Tools/seoul_live.py --app "${SEOUL_APP:-../Seoul.app}" "$@"
