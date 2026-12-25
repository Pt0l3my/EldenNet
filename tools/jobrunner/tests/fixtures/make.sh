#!/bin/sh
# Makes the 7z fixtures of tests/test_archives.py again, with 7-Zip 23.01 (7z), from the invented jobpacks in src/
# (and mill-01.json to mill-30.json, made here as the test makes them). Run it in this folder: sh make.sh
# No encrypted archive is kept here (nothing could check what one holds): the test builds its two, 7zAES over the
# data and over the list of files, from the format, as 7-Zip writes them with -p and -mhe=on.
set -e
cd "$(dirname "$0")"
T=$(mktemp -d)
cp -r src "$T/src"
mkdir -p "$T/src/hollow" "$T/many"                    # an empty folder (git keeps none)
for i in $(seq -w 1 30); do
  printf '{"format": "jobpack/1", "name": "mill-%s", "server": "*", "items": [{"id": "mill-%s", "prompt": "Name windmill number %s."}]}\n' \
    "$i" "$i" "$i" > "$T/many/mill-$i.json"
done
find "$T" -exec touch -d "2026-01-01 00:00:00" {} +
Z="7z a -t7z -bso0 -bsp0 -mtc=off -mta=off"
rm -f ./*.7z
(cd "$T/src" && $Z -m0=LZMA2 -ms=on "$T/lzma2-solid.7z" lanterns.jobpack.json sub notes.txt empty.json hollow)
(cd "$T/src" && $Z -m0=LZMA2 -ms=off -mhc=off "$T/lzma2-plain-header.7z" lanterns.jobpack.json sub notes.txt empty.json hollow)
(cd "$T/src" && $Z -m0=LZMA -ms=on "$T/lzma.7z" lanterns.jobpack.json sub notes.txt)
(cd "$T/src" && $Z -m0=Copy -mhc=off "$T/copy.7z" lanterns.jobpack.json sub notes.txt)
(cd "$T/src" && $Z -m0=Deflate -ms=off "$T/deflate.7z" lanterns.jobpack.json sub notes.txt)
(cd "$T/src" && $Z -m0=BZip2 -ms=on "$T/bzip2.7z" lanterns.jobpack.json sub notes.txt)
(cd "$T/many" && $Z -m0=LZMA2 -ms=on "$T/many-solid.7z" .)
(cd "$T/src" && $Z -m0=PPMd "$T/ppmd.7z" lanterns.jobpack.json sub)
(cd "$T/src" && $Z -m0=BCJ -m1=LZMA2 -mhc=off "$T/bcj.7z" lanterns.jobpack.json sub)
cp "$T"/*.7z .
rm -rf "$T"
ls -l ./*.7z
