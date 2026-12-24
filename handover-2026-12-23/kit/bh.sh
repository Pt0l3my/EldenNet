#!/bin/bash
# build-home: configure, then the targets named, at a low share.
S=${EN_S:?set EN_S to your scratch folder}; cd $S/build-home
cmake . > $S/bhcfg.log 2>&1; echo "cfg $?"
make -j3 -k "$@" > $S/bh.log 2>&1; echo "build $?"
