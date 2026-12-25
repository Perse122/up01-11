@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /utf-8 /EHsc /O2 /W3 main.cpp /link /SUBSYSTEM:WINDOWS /OUT:FazaSchet.exe user32.lib gdi32.lib shell32.lib comctl32.lib advapi32.lib
if errorlevel 1 exit /b 1
del /q main.obj >nul 2>&1
echo build ok
