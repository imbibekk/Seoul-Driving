#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d "${TMPDIR:-/tmp}/seoul.XXXXXXXX")
for test in lane flagship mall hotels trees boards motion routes transit route271 signals foot attention tangents inspection runner delivery store eye; do
  clang++ -O2 -Wall -Wextra -Werror -std=c++20 -ISource/Seoul/Public "Tests/$test.cpp" -o "$tmp/$test"
  if [[ "$test" == lane ]]; then
    "$tmp/lane" > "$tmp/lane.txt"
  elif [[ "$test" == flagship ]]; then
    "$tmp/$test" "$tmp/flag.txt"
    "${PYTHON:-python3}" Tests/flagship.py "$tmp/flag.txt"
  elif [[ "$test" == mall ]]; then
    "$tmp/$test" > "$tmp/mall.txt"
    "${PYTHON:-python3}" Tests/mall.py "$tmp/mall.txt"
  elif [[ "$test" == hotels ]]; then
    "$tmp/hotels" sidewalk > "$tmp/peopletrack.txt"
    "$tmp/hotels" > "$tmp/hoteltrack.txt"
  elif [[ "$test" == boards ]]; then
    "$tmp/boards" "$tmp/panels.txt" "$tmp/jstops.txt" "$tmp/lightcues.txt"
  elif [[ "$test" == route271 ]]; then
    "$tmp/route271" > "$tmp/platform.txt"
  elif [[ "$test" == foot ]]; then
    "$tmp/foot" "$tmp/walk.txt"
    "${PYTHON:-python3}" Tests/route271.py "$tmp/platform.txt" "$tmp/walk.txt"
    "${PYTHON:-python3}" Tests/lane.py "$tmp/lane.txt" "$tmp/walk.txt"
    "${PYTHON:-python3}" Tests/hotels.py "$tmp/hoteltrack.txt" "$tmp/walk.txt"
  elif [[ "$test" == attention ]]; then
    "$tmp/attention" "$tmp/reference.txt"
    "${PYTHON:-python3}" Tests/attention.py "$tmp/walk.txt" "$tmp/reference.txt"
  elif [[ "$test" == trees ]]; then
    "$tmp/$test" > "$tmp/eyes.txt"
    "${PYTHON:-python3}" Tests/trees.py "$tmp/eyes.txt"
  elif [[ "$test" == delivery ]]; then
    "$tmp/$test" "$tmp/arrival.txt" "$tmp/finish.txt"
    "${PYTHON:-python3}" Tests/entrance.py "$tmp/finish.txt"
    "${PYTHON:-python3}" Tests/corridor.py "$tmp/arrival.txt" entrance
  elif [[ "$test" == store ]]; then
    "$tmp/store" "$tmp/visit.txt" "$tmp/shop.txt"
    "${PYTHON:-python3}" Tests/palace.py "$tmp/visit.txt" "$tmp/shop.txt" "$tmp/shopfloor.txt"
  elif [[ "$test" == eye ]]; then
    "$tmp/eye" "$tmp/shop.txt" "$tmp/shopfloor.txt" "$tmp/shoptrack.txt"
  elif [[ "$test" == inspection ]]; then
    "$tmp/$test" "$tmp/route.txt"
    "${PYTHON:-python3}" Tests/corridor.py "$tmp/route.txt"
  else
    "$tmp/$test"
  fi
done
"${PYTHON:-python3}" Tests/check.py
"${PYTHON:-python3}" Tests/boulevard.py
"${PYTHON:-python3}" Tests/screens.py "$tmp/jstops.txt" "$tmp/panels.txt" "$tmp/lightcues.txt"
"${PYTHON:-python3}" Tests/layout.py
bash -n Prepare.command
bash -n Review.command
"${PYTHON:-python3}" Tests/review.py
"${PYTHON:-python3}" Tests/walk.py
"${PYTHON:-python3}" Tests/wear.py "$tmp/peopletrack.txt" "$tmp/walk.txt"
bash -n VerifyPlay.command
bash -n BuildMac.command
"${PYTHON:-python3}" Tests/surfaces.py
"${PYTHON:-python3}" Tests/mac.py
"${PYTHON:-python3}" Tests/graphs.py
bash -n VerifyCity.command
"${PYTHON:-python3}" Tests/metro.py
"${PYTHON:-python3}" Tests/streets.py
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/sound.cpp -o "$tmp/StreetSound"
"$tmp/StreetSound" > "$tmp/drive.pcm"
"${PYTHON:-python3}" Tests/ground.py
"${PYTHON:-python3}" Tests/landscape.py
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/network.cpp -lz -o "$tmp/network"
"$tmp/network"
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/crosswalk.cpp -o "$tmp/crosswalk"
"$tmp/crosswalk"
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/atrium.cpp -o "$tmp/atrium"
"$tmp/atrium"
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/bus.cpp -lz -o "$tmp/bus"
"$tmp/bus"
bash -n VerifyTransit.command
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/shift.cpp -o "$tmp/shift"
"$tmp/shift"
bash -n VerifyShift.command
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/supports.cpp -o "$tmp/supports"
"$tmp/supports"
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/kerb.cpp -o "$tmp/kerb"
"$tmp/kerb"
bash -n VerifyParking.command
bash -n RecordParking.command
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/Seoul/Public Tests/fleet.cpp -o "$tmp/fleet"
"$tmp/fleet"
"${PYTHON:-python3}" Tests/fleet.py
bash -n VerifyFleet.command
bash -n RecordFleet.command
