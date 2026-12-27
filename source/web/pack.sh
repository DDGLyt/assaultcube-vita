#!/bin/sh
# packs the game files into site/ac.bin and site/dados.js
set -e
root=$1; out=$2; tree=$out/dados
mkdir -p "$tree/packs" "$tree/config" "$tree/bot" "$tree/docs" "$out/site"
python3 pack.py "$root" "$out"
cp "$out/licencas.txt" "$out/site/"
(cd "$root/config" && find . -name '*.cfg' -o -name '*.txt') | while read -r f; do
    mkdir -p "$tree/config/$(dirname "$f")"
    cp "$root/config/$f" "$tree/config/$f"
done
cp web.cfg "$tree/config/web.cfg"
cp "$root/bot/bot_names.txt" "$root/bot/bot_skill.cfg" "$root/bot/bot_teams.txt" "$tree/bot/"
cp "$root/docs/package_copyrights.txt" "$tree/docs/"
python3 "$(dirname "$(command -v emcc)")/tools/file_packager.py" "$out/site/ac.bin" --preload "$tree@/" --js-output="$out/site/dados.js" --no-node
