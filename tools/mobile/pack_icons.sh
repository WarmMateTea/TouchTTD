#!/usr/bin/env bash
# Pack the mono icon sheet (media/mobile_icons, from the design session) into one atlas for the game:
#   media/baseset/mobile_icons.png  12 icons per row, 72x72 each, white on transparent (the 4x PNGs);
#   media/baseset/mobile_icons.txt  the icon ids, one per line, in atlas order (the manifest's order).
# The game scales the atlas down to the size it needs (src/mobile_icons.cpp). Rerun after the designer redraws icons.
set -euo pipefail
cd "$(dirname "$0")/../.."
SRC=media/mobile_icons
IDS=$(python3 -c "import json; print('\n'.join(i['id'] for i in json.load(open('$SRC/manifest.json'))))")
echo "$IDS" > media/baseset/mobile_icons.txt
FILES=()
while read -r id; do FILES+=("$SRC/png/72/$id.png"); done <<< "$IDS"
montage "${FILES[@]}" -background none -tile 12x -geometry 72x72+0+0 PNG32:media/baseset/mobile_icons.png
echo "$(wc -l < media/baseset/mobile_icons.txt) icons -> media/baseset/mobile_icons.png ($(identify -format '%wx%h' media/baseset/mobile_icons.png))"
