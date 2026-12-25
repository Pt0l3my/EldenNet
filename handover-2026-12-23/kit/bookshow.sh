#!/bin/bash
# The dashboard with the game closed, over a copy of the fake game's saves, on port 18742, for pictures.
S=${EN_S:?set EN_S to your scratch folder}; B=$S/bookshow
export WINEPREFIX=$S/wineprefix-l1 WINEDEBUG=-all GRACEUI_TEST_PORT=18742
export ELDENNET_TEST_REALM=eval ELDENNET_TEST_SAVES="$(echo "Z:$B/eldenring" | tr / "\\")"
w() { echo "Z:$1" | tr / '\\'; }
exec env -u TMPDIR xvfb-run -a -s "-screen 0 1024x768x24" /usr/lib/wine/wine64 /home/user/eldennet-engine/build-cl/src/en-launcher/eldennet-dashboard.exe --no-dialogs --no-browser --idle-ms 600000 --appdata "$(w $B/appdata)" --game "$(w $B/game/fakegame.exe)" --dll "$(w $B/eldennet/eldennet.dll)"
