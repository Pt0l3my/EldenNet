#!/bin/bash
# The clang-cl tree's tests that are neither a Wine unit suite (winepar.py) nor a fake-game case (after4.sh): the DLL's
# exports and imports, the link rules, the pages and docs builds and the lints. en_devkit_* start a Windows program here
# and run under Wine in winepar.py instead.
cd /home/user/eldennet-engine && ctest --test-dir build-cl --output-on-failure -E "fakegame\.|^en_(prompt|proto|llm|augur|core|store|gal|overlay|shell|launcher)_tests$|^en_devkit_(tests|reading)$"
