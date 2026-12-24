#!/bin/bash
S=${EN_S:?set EN_S to your scratch folder}; cd $S/build-lcl
cmake . > $S/dashcfg.log 2>&1; echo "cfg $?"
ninja -j2 -k 0 ${*:-eldennet-launcher eldennet-dashboard} > $S/dashbuild.log 2>&1; echo "build $?"
