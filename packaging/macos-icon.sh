#!/bin/bash
set -euo pipefail
dest="$1"
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
mkdir "$dir/Bridge.iconset"
for pixels in 16 32 128 256 512; do
    for scale in 1 2; do
        size=$((pixels * scale))
        suffix=''
        if [[ $scale == 2 ]]; then suffix='@2x'; fi
        sips -z "$size" "$size" assets/icon.png --out "$dir/Bridge.iconset/icon_${pixels}x${pixels}$suffix.png" >/dev/null
    done
done
iconutil -c icns "$dir/Bridge.iconset" -o "$dest"
