@echo off
rem Preklad testu jadra setBfree ve Windows (MSVC 2017, x64).
rem Zdroje setBfree se berou beze zmeny z archive\src\setbfree\setBfree.
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

set HERE=%~dp0
set SB=%HERE%..\archive\src\setbfree\setBfree
set OUT=%HERE%build
if not exist "%OUT%" mkdir "%OUT%"

set INC=/I"%HERE%compat" /I"%SB%\src" /I"%SB%\b_overdrive" /I"%SB%\b_whirl" /I"%SB%\b_reverb"
set DEF=/D_CRT_SECURE_NO_WARNINGS /D_USE_MATH_DEFINES /DNDEBUG /D"SHAREDIR=\".\""
set SRC="%SB%\src\tonegen.c" "%SB%\src\vibrato.c" "%SB%\src\midi.c" "%SB%\src\program.c" "%SB%\src\pgmParser.c" "%SB%\src\cfgParser.c" "%SB%\src\state.c" "%SB%\b_overdrive\overdrive.c" "%SB%\b_reverb\reverb.c" "%SB%\b_whirl\whirl.c" "%SB%\b_whirl\eqcomp.c" "%HERE%hammond_wav_test.c"

cl /nologo /O2 /fp:fast /W1 %INC% %DEF% %SRC% /Fo"%OUT%\\" /Fe"%OUT%\hammond_wav_test.exe" /link /SUBSYSTEM:CONSOLE
exit /b %ERRORLEVEL%
