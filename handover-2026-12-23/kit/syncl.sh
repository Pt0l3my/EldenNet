#!/bin/bash
# Syntax only by clang-cl, with build-cl's own flags, its source paths turned to the lcwt work tree. A file is named
# by its path in the tree; one the build does not know is said to be so, never passed over.
S=${EN_S:?set EN_S to your scratch folder}; B=/home/user/eldennet-engine/build-cl; cd $B
one() {
  f=$1; T=$(ninja -t targets all | grep -F "${f#src/*/}.obj" | grep -F "$(echo $f | cut -d/ -f1-2)/" | head -1 | cut -d: -f1)
  [ -z "$T" ] && { echo "== $f: NO TARGET"; return; }
  C=$(ninja -t commands "$T" | grep -F "$f" | tail -1 | sed -e "s#/home/user/eldennet-engine/src#$S/lcwt/src#g" -e "s#/home/user/eldennet-engine/tests#$S/lcwt/tests#g" -e "s#/home/user/eldennet-engine/third_party#$S/lcwt/third_party#g" -e "s# /Fo[^ ]*# /Zs#" -e "s# /Fd[^ ]*##" -e "s# -o [^ ]*# /Zs#" -e "s# /showIncludes##")
  R=$(nice bash -c "$C" 2>&1); x=$?
  echo "== $f exit $x"; echo "$R" | grep -E "error|warning" | head -8
}
export -f one; export S B
printf '%s\n' "$@" | xargs -P2 -I{} bash -c 'one {}'
echo done
