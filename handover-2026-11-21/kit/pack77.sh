#!/bin/bash
# pack77.sh: the package of c77/wt's whole check. Never without the tool's own yes for that commit (K1199). SHEETS=commit: a
# later commit of eldennet-next whose only changes are the sheets, build.py's lists or the job's own file (K345); then its dry run comes first.
set -e
S=/tmp/claude-0/s/673202702535/scratchpad; W=$S/c77/wt; P=$S/c77/pk; V=$S/verify-77; D=$S/c77/pack/77
Z=EldenNet-Read-77; T=$W/build-v-rel; B=read; Y=PACKAGE-MAY-GO; J="p77-\(visit\|compass\|steps\)"
C=$(git -C $W rev-parse HEAD); [ -z "$(git -C $W status --porcelain --untracked-files=no)" ] || { echo "the tree is changed"; exit 1; }
grep "$Y" $V/verify.log | grep -q "on ${C:0:8}" || { echo "THE TOOL HAS NOT SAID $Y on ${C:0:8}: nothing is packed"; [ "$LOOK" = 1 ] || exit 1; echo "(packed to be looked at, never to be sent)"; Z=LOOK-ONLY-77; }
H=$(git -C /home/user/eldennet-next rev-parse ${SHEETS:-$C}); other=$(git -C $W diff --name-only $C $H | grep -v "^tools/spikepkg/README\|^tools/spikepkg/build.py$\|^tools/spikepkg/jobs/$J.toml$" || true)
[ -z "$other" ] || { echo "more than the sheets differs: $other"; exit 1; }
[ -d $P ] || git -C /home/user/eldennet-next worktree add -q --detach $P $H; git -C $P checkout -q --detach $H
mkdir -p $D/built $D/symbols $D/out; find $T/devkit -name 'eldennet-devkit*.pdb' -exec cp -p {} $D/symbols/ \; ; find $T/src -name 'eldennet*.pdb' -exec cp -p {} $D/symbols/ \;
cp -p $T/CMakeCache.txt $D/built/; grep -h "^EN_VERSION_LABEL\|^EN_TRIAL\|^EN_PROBE" $T/CMakeCache.txt
rm -f $D/out/*.zip; cd $P; python3 -B -I tools/spikepkg/build.py $B --build $T --out $D/out/$Z.zip > $D/build.log 2>&1 || { tail -5 $D/build.log; exit 1; }
rm -rf $D/look; mkdir -p $D/look; (cd $D/look && 7z x -y ../out/$Z.zip > /dev/null && ls && cd */ && echo "checksums not OK: $(sha256sum -c SHA256SUMS | grep -vc ': OK' || true)"; ls | tr '\n' ' '; ls jobs; sed -n 1p README*.txt)
for f in $(find $D/look -name '*.exe' -o -name '*.dll'); do n=$(basename $f); m=$(find $T/src $T/devkit -name "$n" -exec cmp -s {} $f \; -print | head -1); echo "$n = ${m:+checked} trial-words: $(grep -c eldennet-trial $f || true)"; done
python3 -I ~/.config/privsweep/privsweep.py files $(find $D/look -type f) | tail -1; sha256sum $D/out/$Z.zip | cut -c1-16; ls -la $D/out | awk 'NR>3{print $5,$9}'
