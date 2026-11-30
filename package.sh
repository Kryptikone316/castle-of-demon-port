#!/bin/bash
# package.sh <game archive> [box art]: assembles the ready-to-run download in dist/.
#   <game archive>  2934-akumanoshiro.zip as published (checked by its SHA-256; it goes in unchanged)
#   [box art]       500x500 PNG for the Ports list (not part of this repository)
# Needs ./build.sh sf3500 first.
set -euo pipefail
cd "$(dirname "$0")"
VERSION=1.0.0
GAME=${1:?usage: ./package.sh <2934-akumanoshiro.zip> [boxart.png]}
ART=${2:-}
SUM=736ed2a8ac3f4ad104c8aa9a72791f6c8c1d8301377ca6dea93d7ac008cc793e
BIN=build-sf3500/castleofdemon.mipsel
[ -f "$BIN" ] || { echo "build first: ./build.sh sf3500" >&2; exit 1; }
echo "$SUM  $GAME" | sha256sum -c --quiet || { echo "not the expected game archive" >&2; exit 1; }

mkdir -p dist
STAGE=$(mktemp -d dist/stage.XXXXXX)
P=$STAGE/castleofdemon
mkdir -p "$P/gamedata" "$P/lang" "$P/levels" "$P/licenses"
cp "package-src/Castle of Demon.sh" "$STAGE/"
cp "$BIN" package-src/run.sh package-src/README.txt package-src/NOTICE.md "$P/"
cp "$GAME" "$P/gamedata/2934-akumanoshiro.zip"
# the readme must go with the game: also where it can be seen without opening the archive
python3 -I -c 'import sys,zipfile
z=zipfile.ZipFile(sys.argv[1]); n=[i for i in z.namelist() if i.rsplit("/",1)[-1]=="readme.txt"]
assert len(n)==1, n
open(sys.argv[2],"wb").write(z.read(n[0]))' "$GAME" "$P/readme-akumanoshiro.txt"
cp lang/README.md lang/stage1.*.txt "$P/lang/"
cp levels/reimagined.lvl "$P/levels/"
cp package-src/licenses/*.txt licenses/*.txt "$P/licenses/"
if [ -n "$ART" ]; then
	mkdir -p "$STAGE/.res"
	cp "$ART" "$P/boxart.png"
	cp "$ART" "$STAGE/.res/Castle of Demon.png"
fi
chmod +x "$STAGE/Castle of Demon.sh" "$P/run.sh" "$P/castleofdemon.mipsel"

OUT=dist/castle-of-demon-sf3500-v$VERSION.zip
rm -f "$OUT"
python3 -I - "$STAGE" "$OUT" <<'PY'
import os, sys, zipfile
stage, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for root, dirs, files in os.walk(stage):
        dirs.sort()
        for name in sorted(files):
            path = os.path.join(root, name)
            z.write(path, os.path.relpath(path, stage))
PY
echo "$OUT ($(stat -c %s "$OUT") bytes); unpacked copy in $STAGE"
sha256sum "$BIN" "$OUT"
