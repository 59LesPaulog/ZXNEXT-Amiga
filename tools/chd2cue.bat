@echo off
rem Convert every .chd in this folder (or the files dropped on this script)
rem to .cue/.bin for AmigaNext CD32. Needs chdman.exe (comes with MAME)
rem in this folder or on PATH.
setlocal
if "%~1"=="" (
  for %%f in (*.chd) do chdman extractcd -i "%%f" -o "%%~dpnf.cue" -ob "%%~dpnf.bin"
) else (
  for %%f in (%*) do chdman extractcd -i "%%~f" -o "%%~dpnf.cue" -ob "%%~dpnf.bin"
)
echo.
echo Done. Copy each .cue with its .bin to the SD card.
pause
