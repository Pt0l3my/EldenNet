#!/bin/bash
cd $EN_S/lcwt
EN_UPDATE_GOLDENS=1 python3 -I tests/pages/preview.py --grace-dev $EN_S/graceui-pin/build/bin/grace-dev --pages src/en-overlay/pages --fixtures tests/pages --work $EN_S/pvw 2>&1 | tail -4
EN_UPDATE_GOLDENS=1 python3 -I tests/pages/browser_check.py --web $EN_S/graceui-pin/web --pages src/en-overlay/pages --fixtures tests/pages --work $EN_S/pvb 2>&1 | tail -6
echo pagechk done
