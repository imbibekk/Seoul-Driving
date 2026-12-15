#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
exec ../Seoul.app/Contents/MacOS/Seoul -Gwanghwamun
