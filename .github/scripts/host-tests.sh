#!/usr/bin/env bash
set -euo pipefail

work=$(mktemp -d "${TMPDIR:-/tmp}/govee-host.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/tests"
cp -R components "$work/"
cp -R tests/*.cpp tests/*.h tests/*.host.yaml tests/esphome_stubs "$work/tests/"
cd "$work"
export CXX=clang++ ESPHOME_PCH_ENABLE=0

for test in protocol dreamview dreamview_status dreamview_switch; do
  echo "C++: $test"
  "$CXX" -std=c++20 -Itests/esphome_stubs "tests/${test}_test.cpp" -lcrypto -o "$test"
  "./$test"
done

tidy_args=(--config-file="$1" --header-filter='.*/govee_h6076/.*')
if [[ $(uname -s) == Darwin ]]; then
  tidy_args+=(--extra-arg="-resource-dir=$(clang++ -print-resource-dir)"
              --extra-arg=-isysroot --extra-arg="$(xcrun --show-sdk-path)"
              --extra-arg="-isystem$(dirname "$(xcrun --find clang++)")/../include/c++/v1")
fi

for test in h6022 h6056_brightness segment_lights music_colors dreamview_brightness; do
  config="tests/$test.host.yaml"
  name=$(awk '/^  name: / {print $2; exit}' "$config")
  build="$PWD/tests/.esphome/build/$name"
  target="$build/.pioenvs/$name"
  echo "ESPHome: $test"
  esphome compile "$config"
  "$target/program"
  sources=("$build/src/govee_h6076/govee_h6076.cpp")
  if [[ $test == h6056_brightness ]]; then
    sources+=("$build/src/govee_h6076/bar_controls.cpp")
  fi
  clang-tidy "${tidy_args[@]}" -p "$target" "${sources[@]}"
done
