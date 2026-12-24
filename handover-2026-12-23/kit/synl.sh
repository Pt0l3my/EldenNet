#!/bin/bash
# Syntax only, a few files at a time, with the small tree's own include paths turned to this work tree.
S=${EN_S:?set EN_S to your scratch folder}; cd $S/lcwt
I=$(cat $S/build-home/src/eldennet/CMakeFiles/en_shell_tests.dir/flags.make $S/build-home/src/en-overlay/CMakeFiles/en_overlay_tests.dir/flags.make $S/build-home/src/en-core/CMakeFiles/en_core_tests.dir/flags.make $S/build-home/src/en-tools/CMakeFiles/en_tools_tests.dir/flags.make | grep CXX_INCLUDES | cut -d= -f2- | tr '\n' ' ' )
printf '%s\n' "$@" | xargs -P3 -I{} sh -c "nice g++ -DTOML_EXCEPTIONS=0 -DTOML_FLOAT_CHARCONV=1 -std=c++20 -fsyntax-only -Wall -Wextra -Wpedantic $I {} 2>&1 | grep -E 'error|warning' | head -6"
echo "syntax done"
