@echo off
rem Build both AmigaNext cores with Vivado on Windows.
rem Run from a "Vivado 2026.x Tcl Shell" or a command prompt where vivado.bat is on PATH
rem (e.g. C:\AMDDesignTools\2026.2\Vivado\bin).
cd /d "%~dp0"
call vivado -mode batch -nojournal -nolog -source build.tcl
call vivado -mode batch -nojournal -nolog -source build.tcl -tclargs aga
echo.
echo Done: build\amiganext.bit and build_aga\amiganext_aga.bit
pause
