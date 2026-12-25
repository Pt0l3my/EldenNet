@echo off
title Voice check
cd /d "%~dp0"
set "PY="
where py >nul 2>nul && set "PY=py -3"
if not defined PY where python >nul 2>nul && set "PY=python"
if not defined PY (
  echo Python 3 was not found on this PC. The Jobrunner needs it too: get it from python.org.
  pause
  exit /b 1
)
%PY% -I voice_check.py
echo.
pause
