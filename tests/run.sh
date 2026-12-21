#!/bin/sh
# Builds and runs the codec test. Needs only g++; the output goes to a temporary directory, not the checkout.
set -e
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
component="$root/esphome/components/ykh531e"
g++ -std=gnu++20 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I"$root/tests/stubs" -I"$component" \
  "$root/tests/test_codec.cpp" "$component/ykh531e.cpp" -o "$out/test_codec"
"$out/test_codec"
