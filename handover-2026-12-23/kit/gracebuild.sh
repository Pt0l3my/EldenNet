#!/bin/bash
# The pinned GraceUI, laid out in $EN_S/graceui-pin (git archive of its commit): grace-dev for Linux (the page checks), then the test build for Windows with its package folder.
S=${EN_S:?set EN_S to your scratch folder}; G=$S/graceui-pin
echo 4 > /proc/$$/autogroup; cd $G && cmake -B build -DCMAKE_BUILD_TYPE=Release > $S/gpin-cfg.log 2>&1; echo "cfg linux $?"
make -C build -j2 grace_dev > $S/gpin-linux.log 2>&1; echo "grace-dev $?"
cmake -B build-cl-test -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$G/cmake/clang-cl-xwin.cmake -DGRACEUI_TEST_EXPORTS=ON -DGRACEUI_UNIT_TESTS=OFF > $S/gpin-cfgcl.log 2>&1; echo "cfg cl $?"
ninja -C build-cl-test -j4 > $S/gpin-cl.log 2>&1; echo "cl $?"
ls build/bin build-cl-test/GraceUI | head -30
cd $G/web && npm ci --no-audit --no-fund > $S/webpin.log 2>&1; echo "npm ci $?"
npm run -s build >> $S/webpin.log 2>&1; echo "web build $?"
