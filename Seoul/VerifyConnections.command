#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
exec "${PYTHON:-/usr/bin/python3}" -B Tests/connection_package.py "$@"
