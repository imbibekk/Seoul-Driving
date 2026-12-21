#!/bin/bash
# Exercise the route graph directly from the game content.
set -euo pipefail
cd "$(dirname "$0")/.."
temp=$(mktemp -d "${TMPDIR:-/tmp}/seoul-routes.XXXXXXXX")
trap 'rm -rf -- "$temp"' EXIT
reference=Reference/Pilot/Junctions
for check in SamilChecks VisitorChoices NamsanChecks; do
  "${CXX:-clang++}" -std=c++20 -O2 -ISource/Seoul/Public -ISource/Seoul/Private -ITests "Tests/$check.cpp" -lz -o "$temp/$check"
  case "$check" in
    SamilChecks) report="Yonsei changes.csv" ;;
    VisitorChoices) report="Visitor choices.csv" ;;
    NamsanChecks) report="Return choices.csv" ;;
  esac
  set -- "$temp/$report"
  if [[ "$check" == SamilChecks ]]; then set -- "$@" "$temp/All.csv"; fi
  "$temp/$check" "$@"
  cmp "$temp/$report" "$reference/$report"
done
echo 'All three route reports match.'
