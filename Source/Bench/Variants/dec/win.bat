@echo off
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
cd Variants\dec
mkdir p
cl 2>&1 | findstr Version
cl /nologo /O2 /c /FAs /Fap\json.asm /I..\json\v ..\json\v\Dg.c /Fop\
cl /nologo /O2 /c /FAs /Fap\jsono.asm /I..\json\v ..\json\v\Cm.c /Fop\
cl /nologo /O2 /c /FAs /Fap\xml.asm /I..\xml\v ..\xml\v\Ij.c /Fop\
dir p
