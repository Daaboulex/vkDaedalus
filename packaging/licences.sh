#!/bin/sh
set -eu

out=${1:?usage: packaging/licences.sh <folder>, run from the repository with the third-party sources in subprojects/}
mkdir -p "$out"
cp LICENSE "$out/LICENSE"
for wrap in subprojects/*.wrap; do
  name=$(basename "$wrap" .wrap)
  directory=subprojects/$(sed -n 's/^directory *= *//p' "$wrap")
  if [ ! -d "$directory" ]; then
    echo "$directory is not there: run meson subprojects download first" >&2
    exit 1
  fi
  licence=$(find "$directory" -maxdepth 1 -name 'LICENSE*' | sort | head -n 1)
  if [ -n "$licence" ]; then
    cp "$licence" "$out/$name-LICENSE"
  elif ! grep -rq 'SPDX-License-Identifier: CC0-1.0' "$directory"; then
    echo "$name comes without a licence text" >&2
    exit 1
  fi
done
